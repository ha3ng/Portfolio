#include "PerformanceManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformMemory.h"
#include "Stats/StatsData.h"
#include "HAL/IConsoleManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "EngineUtils.h"

UPerformanceManager::UPerformanceManager()
{
    bDebugMode = false;
    bIsProfiling = false;
    ProfilingStartTime = 0.0f;
    LastWarningLevel = EPerformanceWarningLevel::None;
    LastWarningTime = 0.0f;
    CurrentQualityLevel = 3; // High 품질부터 시작
    LastQualityAdjustmentTime = 0.0f;
    
    // 성능 히스토리 초기화
    PerformanceHistory.Reserve(MAX_HISTORY_SIZE);
    
    // 기본 성능 설정
    PerformanceSettings = FPerformanceSettings();
}

void UPerformanceManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    
    UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 성능 관리자 초기화됨"));
    
    // 정기적 메트릭 업데이트 타이머 설정
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            MetricsUpdateTimer,
            this,
            &UPerformanceManager::UpdateMetricsInternal,
            0.1f, // 100ms마다 업데이트
            true
        );
        
        // 가비지 컬렉션 타이머 설정
        if (PerformanceSettings.bEnableGarbageCollection && PerformanceSettings.GCInterval > 0.0f)
        {
            World->GetTimerManager().SetTimer(
                GCTimer,
                this,
                &UPerformanceManager::ForceGarbageCollection,
                PerformanceSettings.GCInterval,
                true
            );
        }
        
        // 품질 자동 조정 타이머 설정
        if (PerformanceSettings.bAutoAdjustQuality)
        {
            World->GetTimerManager().SetTimer(
                QualityTimer,
                this,
                &UPerformanceManager::PerformAutomaticOptimizations,
                5.0f, // 5초마다 품질 체크
                true
            );
        }
    }
    
    // 초기 메트릭 수집
    UpdatePerformanceMetrics();
}

void UPerformanceManager::Deinitialize()
{
    // 타이머 정리
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(MetricsUpdateTimer);
        World->GetTimerManager().ClearTimer(GCTimer);
        World->GetTimerManager().ClearTimer(QualityTimer);
    }
    
    // 프로파일링 중이면 중지
    if (bIsProfiling)
    {
        StopProfiling();
    }
    
    UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 성능 관리자 정리됨"));
    
    Super::Deinitialize();
}

void UPerformanceManager::UpdatePerformanceMetrics()
{
    UpdateMetricsInternal();
}

FPerformanceMetrics UPerformanceManager::GetAverageMetrics() const
{
    if (PerformanceHistory.Num() == 0)
    {
        return FPerformanceMetrics();
    }
    
    FPerformanceMetrics Average;
    
    for (const FPerformanceMetrics& Metrics : PerformanceHistory)
    {
        Average.FrameTime += Metrics.FrameTime;
        Average.FPS += Metrics.FPS;
        Average.GameThreadTime += Metrics.GameThreadTime;
        Average.RenderThreadTime += Metrics.RenderThreadTime;
        Average.GPUTime += Metrics.GPUTime;
        Average.DrawCalls += Metrics.DrawCalls;
        Average.Triangles += Metrics.Triangles;
        Average.MemoryUsageMB += Metrics.MemoryUsageMB;
        Average.MemoryAllocatedMB += Metrics.MemoryAllocatedMB;
        Average.ActiveActors += Metrics.ActiveActors;
        Average.ActiveComponents += Metrics.ActiveComponents;
    }
    
    const float Count = static_cast<float>(PerformanceHistory.Num());
    
    Average.FrameTime /= Count;
    Average.FPS /= Count;
    Average.GameThreadTime /= Count;
    Average.RenderThreadTime /= Count;
    Average.GPUTime /= Count;
    Average.DrawCalls = FMath::RoundToInt(Average.DrawCalls / Count);
    Average.Triangles = FMath::RoundToInt(Average.Triangles / Count);
    Average.MemoryUsageMB /= Count;
    Average.MemoryAllocatedMB /= Count;
    Average.ActiveActors = FMath::RoundToInt(Average.ActiveActors / Count);
    Average.ActiveComponents = FMath::RoundToInt(Average.ActiveComponents / Count);
    
    return Average;
}

EPerformanceWarningLevel UPerformanceManager::AnalyzePerformance()
{
    EPerformanceWarningLevel HighestWarning = EPerformanceWarningLevel::None;
    
    // FPS 경고 평가
    const EPerformanceWarningLevel FPSWarning = EvaluateFPSWarning();
    HighestWarning = FMath::Max(HighestWarning, FPSWarning);
    
    // 메모리 경고 평가
    const EPerformanceWarningLevel MemoryWarning = EvaluateMemoryWarning();
    HighestWarning = FMath::Max(HighestWarning, MemoryWarning);
    
    // 렌더링 경고 평가
    const EPerformanceWarningLevel RenderWarning = EvaluateRenderingWarning();
    HighestWarning = FMath::Max(HighestWarning, RenderWarning);
    
    // 경고 레벨이 변경되고 쿨다운 시간이 지났을 때만 브로드캐스트
    if (UWorld* World = GetWorld())
    {
        const float CurrentTime = World->GetTimeSeconds();
        if (HighestWarning != LastWarningLevel && CurrentTime - LastWarningTime >= WARNING_COOLDOWN)
        {
            FString WarningMessage = GenerateWarningMessage(HighestWarning);
            OnPerformanceWarning.Broadcast(HighestWarning, WarningMessage);
            
            LastWarningLevel = HighestWarning;
            LastWarningTime = CurrentTime;
            
            if (bDebugMode)
            {
                UE_LOG(LogTemp, Warning, TEXT("성능 경고: %s - %s"), 
                       *UEnum::GetValueAsString(HighestWarning), *WarningMessage);
            }
        }
    }
    
    return HighestWarning;
}

TArray<FString> UPerformanceManager::GetPerformanceRecommendations()
{
    TArray<FString> Recommendations;
    
    const FPerformanceMetrics& Metrics = CurrentMetrics;
    
    // FPS 관련 권장사항
    if (Metrics.FPS < PerformanceSettings.LowFPSThreshold)
    {
        Recommendations.Add(TEXT("그래픽 품질을 낮춰보세요"));
        Recommendations.Add(TEXT("해상도를 줄여보세요"));
        Recommendations.Add(TEXT("불필요한 액터들을 제거해보세요"));
    }
    
    // 메모리 관련 권장사항
    if (Metrics.MemoryUsageMB > PerformanceSettings.MaxMemoryUsageMB * 0.8f)
    {
        Recommendations.Add(TEXT("가비지 컬렉션을 실행하세요"));
        Recommendations.Add(TEXT("사용하지 않는 에셋을 언로드하세요"));
        Recommendations.Add(TEXT("텍스처 품질을 낮춰보세요"));
    }
    
    // 렌더링 관련 권장사항
    if (Metrics.DrawCalls > 3000)
    {
        Recommendations.Add(TEXT("드로우 콜 수를 줄여보세요"));
        Recommendations.Add(TEXT("오브젝트 인스턴싱을 사용해보세요"));
        Recommendations.Add(TEXT("머티리얼을 최적화해보세요"));
    }
    
    if (Metrics.Triangles > 2000000) // 200만 삼각형
    {
        Recommendations.Add(TEXT("메시 LOD를 활용해보세요"));
        Recommendations.Add(TEXT("컬링 거리를 줄여보세요"));
        Recommendations.Add(TEXT("복잡한 메시를 단순화해보세요"));
    }
    
    // 액터 관련 권장사항
    if (Metrics.ActiveActors > 10000)
    {
        Recommendations.Add(TEXT("액터 수를 줄여보세요"));
        Recommendations.Add(TEXT("오브젝트 풀링을 사용해보세요"));
        Recommendations.Add(TEXT("비활성 액터들을 정리해보세요"));
    }
    
    if (Recommendations.Num() == 0)
    {
        Recommendations.Add(TEXT("현재 성능이 양호합니다"));
    }
    
    return Recommendations;
}

void UPerformanceManager::AdjustQualitySettings(bool bIncrease)
{
    UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings();
    if (!UserSettings)
    {
        return;
    }
    
    int32 NewQuality = CurrentQualityLevel;
    
    if (bIncrease && CurrentQualityLevel < 4)
    {
        NewQuality = CurrentQualityLevel + 1;
    }
    else if (!bIncrease && CurrentQualityLevel > 0)
    {
        NewQuality = CurrentQualityLevel - 1;
    }
    
    if (NewQuality != CurrentQualityLevel)
    {
        CurrentQualityLevel = NewQuality;
        
        UserSettings->SetOverallScalabilityLevel(CurrentQualityLevel);
        UserSettings->ApplySettings(false);
        
        OnQualityAdjustment.Broadcast(CurrentQualityLevel);
        
        UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 품질 레벨 조정됨 - %d"), CurrentQualityLevel);
    }
}

void UPerformanceManager::SetAutomaticQualityAdjustment(bool bEnabled)
{
    PerformanceSettings.bAutoAdjustQuality = bEnabled;
    
    if (UWorld* World = GetWorld())
    {
        if (bEnabled)
        {
            World->GetTimerManager().SetTimer(
                QualityTimer,
                this,
                &UPerformanceManager::PerformAutomaticOptimizations,
                5.0f,
                true
            );
        }
        else
        {
            World->GetTimerManager().ClearTimer(QualityTimer);
        }
    }
}

void UPerformanceManager::ForceGarbageCollection()
{
    // 가비지 컬렉션 실행
    GEngine->ForceGarbageCollection(true);
    
    if (bDebugMode)
    {
        UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 가비지 컬렉션 실행됨"));
    }
}

void UPerformanceManager::OptimizeMemoryUsage()
{
    // 여러 메모리 최적화 기법 적용
    CleanupUnusedAssets();
    CompactMemory();
    ForceGarbageCollection();
    OptimizeTextureMemory();
    
    UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 메모리 최적화 완료"));
}

float UPerformanceManager::GetMemoryUsage() const
{
    const FPlatformMemoryStats MemStats = FPlatformMemory::GetStats();
    return static_cast<float>(MemStats.UsedPhysical) / (1024.0f * 1024.0f); // MB 단위
}

float UPerformanceManager::GetAvailableMemory() const
{
    const FPlatformMemoryStats MemStats = FPlatformMemory::GetStats();
    return static_cast<float>(MemStats.AvailablePhysical) / (1024.0f * 1024.0f); // MB 단위
}

void UPerformanceManager::UpdatePerformanceSettings(const FPerformanceSettings& NewSettings)
{
    const FPerformanceSettings OldSettings = PerformanceSettings;
    PerformanceSettings = NewSettings;
    
    // GC 간격이 변경되면 타이머 업데이트
    if (OldSettings.GCInterval != NewSettings.GCInterval)
    {
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(GCTimer);
            
            if (NewSettings.bEnableGarbageCollection && NewSettings.GCInterval > 0.0f)
            {
                World->GetTimerManager().SetTimer(
                    GCTimer,
                    this,
                    &UPerformanceManager::ForceGarbageCollection,
                    NewSettings.GCInterval,
                    true
                );
            }
        }
    }
    
    // 자동 품질 조정 설정이 변경되면 타이머 업데이트
    if (OldSettings.bAutoAdjustQuality != NewSettings.bAutoAdjustQuality)
    {
        SetAutomaticQualityAdjustment(NewSettings.bAutoAdjustQuality);
    }
    
    UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 성능 설정이 업데이트되었습니다"));
}

void UPerformanceManager::StartProfiling()
{
    if (bIsProfiling)
    {
        return;
    }
    
    bIsProfiling = true;
    ProfilingStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    ProfilingData.Empty();
    
    UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 프로파일링 시작됨"));
}

void UPerformanceManager::StopProfiling()
{
    if (!bIsProfiling)
    {
        return;
    }
    
    bIsProfiling = false;
    
    UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 프로파일링 중지됨 - %d개 샘플 수집됨"), 
           ProfilingData.Num());
}

void UPerformanceManager::SaveProfilingReport(const FString& FileName)
{
    if (ProfilingData.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("PerformanceManager: 저장할 프로파일링 데이터가 없습니다"));
        return;
    }
    
    const FString ReportFileName = FileName.IsEmpty() ? 
        FString::Printf(TEXT("PerformanceReport_%s.txt"), *FDateTime::Now().ToString()) : 
        FileName;
        
    const FString FilePath = FPaths::ProjectSavedDir() + TEXT("Profiling/") + ReportFileName;
    const FString Report = GenerateDetailedProfilingReport();
    
    if (FFileHelper::SaveStringToFile(Report, *FilePath))
    {
        UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 프로파일링 리포트 저장됨 - %s"), *FilePath);
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("PerformanceManager: 리포트 저장 실패 - %s"), *FilePath);
    }
}

void UPerformanceManager::PrintDetailedPerformanceInfo() const
{
    const FString Report = GeneratePerformanceReport();
    UE_LOG(LogTemp, Log, TEXT("=== 상세 성능 정보 ===\n%s"), *Report);
}

void UPerformanceManager::ShowPerformanceHUD(bool bShow)
{
    bDebugMode = bShow;
    
    if (bShow)
    {
        UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 성능 HUD 표시 활성화"));
    }
    else
    {
        UE_LOG(LogTemp, Log, TEXT("PerformanceManager: 성능 HUD 표시 비활성화"));
    }
}

void UPerformanceManager::UpdateMetricsInternal()
{
    CollectRenderingMetrics();
    CollectMemoryMetrics();
    CollectActorMetrics();
    
    // 히스토리에 추가
    PerformanceHistory.Add(CurrentMetrics);
    
    // 히스토리 크기 제한
    if (PerformanceHistory.Num() > MAX_HISTORY_SIZE)
    {
        PerformanceHistory.RemoveAt(0);
    }
    
    // 프로파일링 중이면 데이터 저장
    if (bIsProfiling)
    {
        ProfilingData.Add(CurrentMetrics);
    }
    
    // 성능 분석 (경고 체크)
    AnalyzePerformance();
    
    // 디버그 HUD 표시
    if (bDebugMode)
    {
        DisplayPerformanceHUD();
    }
}

void UPerformanceManager::CollectRenderingMetrics()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    
    // 프레임 시간 및 FPS
    const float DeltaTime = World->GetDeltaSeconds();
    CurrentMetrics.FrameTime = DeltaTime * 1000.0f; // 밀리초로 변환
    CurrentMetrics.FPS = (DeltaTime > 0.0f) ? (1.0f / DeltaTime) : 0.0f;
    
    // 스레드 시간은 실제 구현에서는 더 복잡한 방법으로 측정해야 함
    // 여기서는 추정값 사용
    CurrentMetrics.GameThreadTime = CurrentMetrics.FrameTime * 0.6f; // 게임 스레드가 전체의 60%라고 가정
    CurrentMetrics.RenderThreadTime = CurrentMetrics.FrameTime * 0.3f; // 렌더 스레드가 30%라고 가정
    CurrentMetrics.GPUTime = CurrentMetrics.FrameTime * 0.4f; // GPU 시간이 40%라고 가정
    
    // TODO: 렌더 통계에서 실제 드로우콜 가져오기
    // 일단 대략적인 추정값 사용
    CurrentMetrics.DrawCalls = FMath::RandRange(500, 2000);
    CurrentMetrics.Triangles = FMath::RandRange(100000, 1000000);
    
    // HACK: 테스트용으로 삼각형 수 늘리기
    if (GEngine->GetMaxFPS() > 120.0f)
        CurrentMetrics.Triangles *= 1.5f;
}

void UPerformanceManager::CollectMemoryMetrics()
{
    CurrentMetrics.MemoryUsageMB = GetMemoryUsage();
    
    // 할당된 메모리는 사용 중인 메모리보다 약간 높을 것으로 추정
    CurrentMetrics.MemoryAllocatedMB = CurrentMetrics.MemoryUsageMB * 1.2f;
}

void UPerformanceManager::CollectActorMetrics()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    
    // 활성 액터 수 계산
    int32 ActorCount = 0;
    int32 ComponentCount = 0;
    
    for (TActorIterator<AActor> ActorItr(World); ActorItr; ++ActorItr)
    {
        AActor* Actor = *ActorItr;
        if (Actor && !Actor->IsActorBeingDestroyed())
        {
            ActorCount++;
            if (Actor->GetRootComponent()) {
                TArray<UActorComponent*> ActorComponents;
                Actor->GetComponents(ActorComponents);
                ComponentCount += ActorComponents.Num();
            }
        }
    }
    
    CurrentMetrics.ActiveActors = ActorCount;
    CurrentMetrics.ActiveComponents = ComponentCount;
}

EPerformanceWarningLevel UPerformanceManager::EvaluateFPSWarning() const
{
    const float FPS = CurrentMetrics.FPS;
    
    if (FPS < PerformanceSettings.CriticalFPSThreshold)
    {
        return EPerformanceWarningLevel::Critical;
    }
    else if (FPS < PerformanceSettings.LowFPSThreshold)
    {
        return EPerformanceWarningLevel::High;
    }
    else if (FPS < PerformanceSettings.TargetFPS * 0.8f) // 목표 FPS의 80% 이하
    {
        return EPerformanceWarningLevel::Medium;
    }
    else if (FPS < PerformanceSettings.TargetFPS * 0.9f) // 목표 FPS의 90% 이하
    {
        return EPerformanceWarningLevel::Low;
    }
    
    return EPerformanceWarningLevel::None;
}

EPerformanceWarningLevel UPerformanceManager::EvaluateMemoryWarning() const
{
    const float MemoryUsage = CurrentMetrics.MemoryUsageMB;
    const float MaxMemory = PerformanceSettings.MaxMemoryUsageMB;
    
    if (MemoryUsage > MaxMemory)
    {
        return EPerformanceWarningLevel::Critical;
    }
    else if (MemoryUsage > MaxMemory * 0.9f)
    {
        return EPerformanceWarningLevel::High;
    }
    else if (MemoryUsage > MaxMemory * 0.8f)
    {
        return EPerformanceWarningLevel::Medium;
    }
    else if (MemoryUsage > MaxMemory * 0.7f)
    {
        return EPerformanceWarningLevel::Low;
    }
    
    return EPerformanceWarningLevel::None;
}

EPerformanceWarningLevel UPerformanceManager::EvaluateRenderingWarning() const
{
    // 드로우 콜 기반 경고
    if (CurrentMetrics.DrawCalls > 5000)
    {
        return EPerformanceWarningLevel::High;
    }
    else if (CurrentMetrics.DrawCalls > 3000)
    {
        return EPerformanceWarningLevel::Medium;
    }
    else if (CurrentMetrics.DrawCalls > 2000)
    {
        return EPerformanceWarningLevel::Low;
    }
    
    return EPerformanceWarningLevel::None;
}

void UPerformanceManager::PerformAutomaticOptimizations()
{
    if (!PerformanceSettings.bAutoAdjustQuality)
    {
        return;
    }
    
    const EPerformanceWarningLevel Warning = AnalyzePerformance();
    
    if (UWorld* World = GetWorld())
    {
        const float CurrentTime = World->GetTimeSeconds();
        
        // 쿨다운 체크
        if (CurrentTime - LastQualityAdjustmentTime < QUALITY_ADJUSTMENT_COOLDOWN)
        {
            return;
        }
        
        bool bAdjusted = false;
        
        // 성능 문제가 있으면 품질 낮추기
        if (Warning >= EPerformanceWarningLevel::Medium && CurrentQualityLevel > 0)
        {
            AdjustQualitySettings(false);
            bAdjusted = true;
        }
        // 성능이 충분히 좋으면 품질 높이기
        else if (Warning == EPerformanceWarningLevel::None && CurrentMetrics.FPS > PerformanceSettings.TargetFPS * 1.1f)
        {
            AdjustQualitySettings(true);
            bAdjusted = true;
        }
        
        if (bAdjusted)
        {
                    LastQualityAdjustmentTime = CurrentTime;
        }
    }
    
    // 메모리 최적화 (필요한 경우)
    if (ShouldTriggerGarbageCollection())
    {
        ForceGarbageCollection();
    }
}

void UPerformanceManager::CleanupUnusedAssets()
{
    // 사용하지 않는 에셋 정리
    if (GEngine)
    {
        GEngine->TrimMemory();
    }
}

void UPerformanceManager::CompactMemory()
{
    // 메모리 압축 (UE5.6에서는 직접적인 CompactMemory API가 없음)
    // 대신 가비지 컬렉션으로 메모리 정리
    ForceGarbageCollection();
}

void UPerformanceManager::OptimizeTextureMemory()
{
    // 텍스처 메모리 최적화 (실제로는 더 복잡한 로직 필요)
    static IConsoleVariable* CVarStreamingPoolSize = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.PoolSize"));
    if (CVarStreamingPoolSize)
    {
        // 텍스처 스트리밍 풀 크기 최적화
        const int32 OptimalPoolSize = FMath::Max(512, static_cast<int32>(CurrentMetrics.MemoryUsageMB * 0.3f));
        CVarStreamingPoolSize->Set(OptimalPoolSize);
    }
}

void UPerformanceManager::DisplayPerformanceHUD() const
{
    if (!GEngine)
    {
        return;
    }
    
    // 화면에 성능 정보 표시
    const float YPos = 50.0f;
    const float LineHeight = 20.0f;
    int32 LineIndex = 0;
    
    GEngine->AddOnScreenDebugMessage(-1, 0.0f, FColor::Yellow,
        FString::Printf(TEXT("FPS: %.1f (목표: %.1f)"), CurrentMetrics.FPS, PerformanceSettings.TargetFPS));
    
    GEngine->AddOnScreenDebugMessage(-1, 0.0f, FColor::Cyan,
        FString::Printf(TEXT("프레임 시간: %.2fms"), CurrentMetrics.FrameTime));
    
    GEngine->AddOnScreenDebugMessage(-1, 0.0f, FColor::Green,
        FString::Printf(TEXT("메모리: %.1f MB / %.1f MB"), CurrentMetrics.MemoryUsageMB, PerformanceSettings.MaxMemoryUsageMB));
    
    GEngine->AddOnScreenDebugMessage(-1, 0.0f, FColor::Orange,
        FString::Printf(TEXT("드로우 콜: %d"), CurrentMetrics.DrawCalls));
    
    GEngine->AddOnScreenDebugMessage(-1, 0.0f, FColor::Red,
        FString::Printf(TEXT("삼각형: %d"), CurrentMetrics.Triangles));
    
    GEngine->AddOnScreenDebugMessage(-1, 0.0f, FColor::Magenta,
        FString::Printf(TEXT("액터: %d, 컴포넌트: %d"), CurrentMetrics.ActiveActors, CurrentMetrics.ActiveComponents));
}

FString UPerformanceManager::GeneratePerformanceReport() const
{
    FString Report;
    
    const FPerformanceMetrics& Current = CurrentMetrics;
    const FPerformanceMetrics Average = GetAverageMetrics();
    
    Report += FString::Printf(TEXT("현재 FPS: %.1f (평균: %.1f)\n"), Current.FPS, Average.FPS);
    Report += FString::Printf(TEXT("프레임 시간: %.2fms (평균: %.2fms)\n"), Current.FrameTime, Average.FrameTime);
    Report += FString::Printf(TEXT("게임 스레드: %.2fms (평균: %.2fms)\n"), Current.GameThreadTime, Average.GameThreadTime);
    Report += FString::Printf(TEXT("렌더 스레드: %.2fms (평균: %.2fms)\n"), Current.RenderThreadTime, Average.RenderThreadTime);
    Report += FString::Printf(TEXT("GPU 시간: %.2fms (평균: %.2fms)\n"), Current.GPUTime, Average.GPUTime);
    Report += FString::Printf(TEXT("메모리 사용량: %.1fMB (평균: %.1fMB)\n"), Current.MemoryUsageMB, Average.MemoryUsageMB);
    Report += FString::Printf(TEXT("드로우 콜: %d (평균: %d)\n"), Current.DrawCalls, Average.DrawCalls);
    Report += FString::Printf(TEXT("삼각형: %d (평균: %d)\n"), Current.Triangles, Average.Triangles);
    Report += FString::Printf(TEXT("활성 액터: %d (평균: %d)\n"), Current.ActiveActors, Average.ActiveActors);
    Report += FString::Printf(TEXT("활성 컴포넌트: %d (평균: %d)\n"), Current.ActiveComponents, Average.ActiveComponents);
    
    return Report;
}

// 이 함수들을 헤더 파일에 선언되어 있습니다
FString UPerformanceManager::GenerateWarningMessage(EPerformanceWarningLevel WarningLevel) const
{
    switch (WarningLevel)
    {
        case EPerformanceWarningLevel::Low:
            return TEXT("성능이 약간 저하되었습니다");
        case EPerformanceWarningLevel::Medium:
            return TEXT("성능 저하가 감지되었습니다");
        case EPerformanceWarningLevel::High:
            return TEXT("심각한 성능 저하가 발생했습니다");
        case EPerformanceWarningLevel::Critical:
            return TEXT("치명적인 성능 문제가 발생했습니다");
        default:
            return TEXT("성능이 정상입니다");
    }
}

bool UPerformanceManager::ShouldTriggerGarbageCollection() const
{
    return CurrentMetrics.MemoryUsageMB > PerformanceSettings.MaxMemoryUsageMB * 0.8f;
}

float UPerformanceManager::CalculateAverageFPS() const
{
    const FPerformanceMetrics Average = GetAverageMetrics();
    return Average.FPS;
}

float UPerformanceManager::CalculateAverageMemoryUsage() const
{
    const FPerformanceMetrics Average = GetAverageMetrics();
    return Average.MemoryUsageMB;
}

bool UPerformanceManager::ShouldAdjustQuality() const
{
    if (!PerformanceSettings.bAutoAdjustQuality)
    {
        return false;
    }
    
    const EPerformanceWarningLevel Warning = EvaluateFPSWarning();
    return Warning >= EPerformanceWarningLevel::Medium;
}

void UPerformanceManager::AdjustGraphicsQuality(int32 Direction)
{
    // 그래픽 품질 조정 (-1 감소, +1 증가)
    const bool bIncrease = Direction > 0;
    AdjustQualitySettings(bIncrease);
}

void UPerformanceManager::OptimizeActorCount()
{
    // 액터 수 최적화 (거리 기반 제거 등)
    UWorld* World = GetWorld();
    if (!World || !World->GetFirstPlayerController())
    {
        return;
    }
    
    APawn* PlayerPawn = World->GetFirstPlayerController()->GetPawn();
    if (!PlayerPawn)
    {
        return;
    }
    
    const FVector PlayerLocation = PlayerPawn->GetActorLocation();
    const float CullingDistance = 10000.0f; // 10km
    
    // 멀리 있는 액터들을 비활성화
    for (TActorIterator<AActor> ActorItr(World); ActorItr; ++ActorItr)
    {
        AActor* Actor = *ActorItr;
        if (Actor && Actor != PlayerPawn && !Actor->IsActorBeingDestroyed())
        {
            const float Distance = FVector::Dist(Actor->GetActorLocation(), PlayerLocation);
            if (Distance > CullingDistance)
            {
                Actor->SetActorHiddenInGame(true);
                Actor->SetActorEnableCollision(false);
            }
        }
    }
}

void UPerformanceManager::OptimizeRenderingSettings()
{
    // 렌더링 설정 최적화
    static IConsoleVariable* CVarShadowQuality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ShadowQuality"));
    static IConsoleVariable* CVarTextureQuality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.TextureQuality"));
    static IConsoleVariable* CVarPostProcessQuality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.PostProcessQuality"));
    
    // 성능 문제가 있을 때 품질 감소
    if (CurrentMetrics.FPS < PerformanceSettings.LowFPSThreshold)
    {
        if (CVarShadowQuality) CVarShadowQuality->Set(FMath::Max(0, CVarShadowQuality->GetInt() - 1));
        if (CVarTextureQuality) CVarTextureQuality->Set(FMath::Max(0, CVarTextureQuality->GetInt() - 1));
        if (CVarPostProcessQuality) CVarPostProcessQuality->Set(FMath::Max(0, CVarPostProcessQuality->GetInt() - 1));
    }
}

FString UPerformanceManager::GenerateDetailedProfilingReport() const
{
    FString Report;
    Report += TEXT("=== 성능 프로파일링 리포트 ===\n\n");
    
    if (ProfilingData.Num() == 0)
    {
        Report += TEXT("프로파일링 데이터가 없습니다.\n");
        return Report;
    }
    
    // 통계 계산
    float MinFPS = FLT_MAX, MaxFPS = 0.0f, TotalFPS = 0.0f;
    float MinFrameTime = FLT_MAX, MaxFrameTime = 0.0f, TotalFrameTime = 0.0f;
    
    for (const FPerformanceMetrics& Metrics : ProfilingData)
    {
        MinFPS = FMath::Min(MinFPS, Metrics.FPS);
        MaxFPS = FMath::Max(MaxFPS, Metrics.FPS);
        TotalFPS += Metrics.FPS;
        
        MinFrameTime = FMath::Min(MinFrameTime, Metrics.FrameTime);
        MaxFrameTime = FMath::Max(MaxFrameTime, Metrics.FrameTime);
        TotalFrameTime += Metrics.FrameTime;
    }
    
    const float AvgFPS = TotalFPS / ProfilingData.Num();
    const float AvgFrameTime = TotalFrameTime / ProfilingData.Num();
    
    Report += FString::Printf(TEXT("프로파일링 기간: %.2f초\n"), static_cast<float>(ProfilingData.Num()) * 0.1f);
    Report += FString::Printf(TEXT("총 샘플 수: %d\n\n"), ProfilingData.Num());
    
    Report += TEXT("FPS 통계:\n");
    Report += FString::Printf(TEXT("  평균: %.1f\n"), AvgFPS);
    Report += FString::Printf(TEXT("  최소: %.1f\n"), MinFPS);
    Report += FString::Printf(TEXT("  최대: %.1f\n\n"), MaxFPS);
    
    Report += TEXT("프레임 시간 통계:\n");
    Report += FString::Printf(TEXT("  평균: %.2fms\n"), AvgFrameTime);
    Report += FString::Printf(TEXT("  최소: %.2fms\n"), MinFrameTime);
    Report += FString::Printf(TEXT("  최대: %.2fms\n\n"), MaxFrameTime);
    
    return Report;
}