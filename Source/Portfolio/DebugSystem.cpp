#include "DebugSystem.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformMemory.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "HAL/PlatformProcess.h"

UDebugSystem::UDebugSystem()
{
    MessageCounter = 0;
    
    // 기본 디버그 설정
    DebugSettings = FDebugSettings();
    
    // 로그 파일 경로 설정
    LogFilePath = FPaths::ProjectLogDir() + TEXT("DebugSystem_") + FDateTime::Now().ToString() + TEXT(".log");
}

void UDebugSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    
    // 내장 명령어 등록
    RegisterBuiltInCommands();
    
    UE_LOG(LogTemp, Log, TEXT("DebugSystem: 디버그 시스템 초기화됨"));
    
    // 초기 시스템 정보 로그
    DebugLog(TEXT("디버그 시스템이 시작되었습니다"), EDebugLogLevel::Log, EDebugCategory::General);
}

void UDebugSystem::Deinitialize()
{
    // 마지막 로그 저장
    if (DebugSettings.bEnableFileLogging && !CurrentLogContent.IsEmpty())
    {
        FFileHelper::SaveStringToFile(CurrentLogContent, *LogFilePath, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
    }
    
    UE_LOG(LogTemp, Log, TEXT("DebugSystem: 디버그 시스템 정리됨"));
    
    Super::Deinitialize();
}

void UDebugSystem::DebugLog(const FString& Message, EDebugLogLevel InLogLevel, EDebugCategory Category)
{
    // 카테고리 필터링
    if (!IsCategoryEnabled(Category))
    {
        return;
    }
    
    // 로그 레벨 필터링
    if (static_cast<int32>(InLogLevel) < static_cast<int32>(DebugSettings.MinLogLevel))
    {
        return;
    }
    
    const FString Timestamp = FDateTime::Now().ToString();
    const FString CategoryStr = GetCategoryString(Category);
    const FString LogLevelStr = GetLogLevelString(InLogLevel);
    const FString FormattedMessage = FString::Printf(TEXT("[%s][%s][%s] %s"), 
                                                     *Timestamp, *CategoryStr, *LogLevelStr, *Message);
    
    // 콘솔 출력
    switch (InLogLevel)
    {
        case EDebugLogLevel::Verbose:
            UE_LOG(LogTemp, VeryVerbose, TEXT("%s"), *FormattedMessage);
            break;
        case EDebugLogLevel::Log:
            UE_LOG(LogTemp, Log, TEXT("%s"), *FormattedMessage);
            break;
        case EDebugLogLevel::Warning:
            UE_LOG(LogTemp, Warning, TEXT("%s"), *FormattedMessage);
            break;
        case EDebugLogLevel::Error:
            UE_LOG(LogTemp, Error, TEXT("%s"), *FormattedMessage);
            break;
        case EDebugLogLevel::Fatal:
            UE_LOG(LogTemp, Fatal, TEXT("%s"), *FormattedMessage);
            break;
    }
    
    // 화면 출력
    if (DebugSettings.bEnableOnScreenLogging)
    {
        const FColor MessageColor = GetColorForLogLevel(InLogLevel);
        AddOnScreenMessage(FormattedMessage, MessageColor);
    }
    
    // 파일 출력
    if (DebugSettings.bEnableFileLogging)
    {
        WriteToLogFile(FormattedMessage);
    }
    
    // 델리게이트 브로드캐스트
    OnDebugMessage.Broadcast(InLogLevel, Category, Message);
}

void UDebugSystem::DebugLogWarning(const FString& Message, EDebugCategory Category)
{
    DebugLog(Message, EDebugLogLevel::Warning, Category);
}

void UDebugSystem::DebugLogError(const FString& Message, EDebugCategory Category)
{
    DebugLog(Message, EDebugLogLevel::Error, Category);
}

void UDebugSystem::DrawDebugSphere(const FVector& Center, float Radius, const FColor& Color, float Duration)
{
    if (!DebugSettings.bEnableDrawDebug || !GetWorld())
    {
        return;
    }
    
    ::DrawDebugSphere(GetWorld(), Center, Radius, 24, Color, Duration > 0, Duration);
}

void UDebugSystem::DrawDebugBox(const FVector& Center, const FVector& Extent, const FColor& Color, float Duration)
{
    if (!DebugSettings.bEnableDrawDebug || !GetWorld())
    {
        return;
    }
    
    ::DrawDebugBox(GetWorld(), Center, Extent, Color, Duration > 0, Duration);
}

void UDebugSystem::DrawDebugLine(const FVector& Start, const FVector& End, const FColor& Color, float Duration)
{
    if (!DebugSettings.bEnableDrawDebug || !GetWorld())
    {
        return;
    }
    
    ::DrawDebugLine(GetWorld(), Start, End, Color, Duration > 0, Duration, 0, 2.0f);
}

void UDebugSystem::DrawDebugString(const FVector& Location, const FString& Text, const FColor& Color, float Duration)
{
    if (!DebugSettings.bEnableDrawDebug || !GetWorld())
    {
        return;
    }
    
    ::DrawDebugString(GetWorld(), Location, Text, nullptr, Color, Duration);
}

void UDebugSystem::DrawDebugCone(const FVector& Origin, const FVector& Direction, float Length, float AngleWidth, float AngleHeight, const FColor& Color, float Duration)
{
    if (!DebugSettings.bEnableDrawDebug || !GetWorld())
    {
        return;
    }
    
    ::DrawDebugCone(GetWorld(), Origin, Direction, Length, AngleWidth, AngleHeight, 12, Color, Duration > 0, Duration);
}

void UDebugSystem::DebugActor(AActor* Actor, bool bDetailed)
{
    if (!Actor) return;
    
    FString ActorInfo = FString::Printf(TEXT("=== 액터 디버그 정보: %s ==="), *Actor->GetName());
    DebugLog(ActorInfo, EDebugLogLevel::Log, EDebugCategory::General);
    
    DebugLog(FString::Printf(TEXT("클래스: %s"), *Actor->GetClass()->GetName()), EDebugLogLevel::Log, EDebugCategory::General);
    DebugLog(FString::Printf(TEXT("위치: %s"), *Actor->GetActorLocation().ToString()), EDebugLogLevel::Log, EDebugCategory::General);
    DebugLog(FString::Printf(TEXT("회전: %s"), *Actor->GetActorRotation().ToString()), EDebugLogLevel::Log, EDebugCategory::General);
    DebugLog(FString::Printf(TEXT("스케일: %s"), *Actor->GetActorScale().ToString()), EDebugLogLevel::Log, EDebugCategory::General);
    DebugLog(FString::Printf(TEXT("숨김 여부: %s"), Actor->IsHidden() ? TEXT("예") : TEXT("아니오")), EDebugLogLevel::Log, EDebugCategory::General);
    DebugLog(FString::Printf(TEXT("틱 활성화: %s"), Actor->IsActorTickEnabled() ? TEXT("예") : TEXT("아니오")), EDebugLogLevel::Log, EDebugCategory::General);
    
    if (bDetailed)
    {
        // 컴포넌트 정보
        TArray<UActorComponent*> Components;
        Actor->GetComponents(Components);
        DebugLog(FString::Printf(TEXT("컴포넌트 수: %d"), Components.Num()), EDebugLogLevel::Log, EDebugCategory::General);
        
        for (UActorComponent* Component : Components)
        {
            if (Component)
            {
                DebugLog(FString::Printf(TEXT("  - %s (%s)"), *Component->GetName(), *Component->GetClass()->GetName()), 
                        EDebugLogLevel::Log, EDebugCategory::General);
            }
        }
    }
    
    // 시각적 디버깅
    if (DebugSettings.bEnableDrawDebug)
    {
        DrawDebugSphere(Actor->GetActorLocation(), 100.0f, FColor::Red, 5.0f);
        DrawDebugString(Actor->GetActorLocation() + FVector(0, 0, 120), Actor->GetName(), FColor::White, 5.0f);
    }
}

void UDebugSystem::DebugComponent(UActorComponent* Component)
{
    if (!Component) return;
    
    FString ComponentInfo = FString::Printf(TEXT("=== 컴포넌트 디버그 정보: %s ==="), *Component->GetName());
    DebugLog(ComponentInfo, EDebugLogLevel::Log, EDebugCategory::General);
    
    DebugLog(FString::Printf(TEXT("클래스: %s"), *Component->GetClass()->GetName()), EDebugLogLevel::Log, EDebugCategory::General);
    DebugLog(FString::Printf(TEXT("활성화: %s"), Component->IsActive() ? TEXT("예") : TEXT("아니오")), EDebugLogLevel::Log, EDebugCategory::General);
    DebugLog(FString::Printf(TEXT("소유자: %s"), Component->GetOwner() ? *Component->GetOwner()->GetName() : TEXT("없음")), EDebugLogLevel::Log, EDebugCategory::General);
    
    // Scene Component인 경우 위치 정보 추가
    if (USceneComponent* SceneComp = Cast<USceneComponent>(Component))
    {
        DebugLog(FString::Printf(TEXT("상대 위치: %s"), *SceneComp->GetRelativeLocation().ToString()), EDebugLogLevel::Log, EDebugCategory::General);
        DebugLog(FString::Printf(TEXT("월드 위치: %s"), *SceneComp->GetComponentLocation().ToString()), EDebugLogLevel::Log, EDebugCategory::General);
    }
}

void UDebugSystem::DebugActorsInRadius(const FVector& Center, float Radius, TSubclassOf<AActor> ActorClass)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    
    int32 ActorCount = 0;
    
    for (TActorIterator<AActor> ActorItr(World, ActorClass); ActorItr; ++ActorItr)
    {
        AActor* Actor = *ActorItr;
        if (Actor && FVector::Dist(Actor->GetActorLocation(), Center) <= Radius)
        {
            DebugActor(Actor, false);
            ActorCount++;
            
            // 시각적 표시
            DrawDebugLine(Center, Actor->GetActorLocation(), FColor::Green, 5.0f);
        }
    }
    
    DebugLog(FString::Printf(TEXT("반경 %.1f 내에서 %d개의 액터를 찾았습니다"), Radius, ActorCount), 
             EDebugLogLevel::Log, EDebugCategory::General);
    
    // 검색 범위 표시
    DrawDebugSphere(Center, Radius, FColor::Yellow, 5.0f);
}

void UDebugSystem::StartProfiling(const FString& ProfileName)
{
    if (ProfileName.IsEmpty())
    {
        DebugLogWarning(TEXT("프로파일 이름이 비어있습니다"), EDebugCategory::Performance);
        return;
    }
    
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    
    ProfilingStartTimes.Add(ProfileName, World->GetTimeSeconds());
    DebugLog(FString::Printf(TEXT("프로파일링 시작: %s"), *ProfileName), EDebugLogLevel::Log, EDebugCategory::Performance);
}

void UDebugSystem::StopProfiling(const FString& ProfileName)
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    
    const float* StartTime = ProfilingStartTimes.Find(ProfileName);
    if (!StartTime)
    {
        DebugLogWarning(FString::Printf(TEXT("프로파일을 찾을 수 없습니다: %s"), *ProfileName), EDebugCategory::Performance);
        return;
    }
    
    const float ElapsedTime = World->GetTimeSeconds() - *StartTime;
    ProfilingResults.Add(ProfileName, ElapsedTime);
    ProfilingStartTimes.Remove(ProfileName);
    
    DebugLog(FString::Printf(TEXT("프로파일링 완료: %s - %.3fms"), *ProfileName, ElapsedTime * 1000.0f), 
             EDebugLogLevel::Log, EDebugCategory::Performance);
}

void UDebugSystem::ProfileFunction(const FString& FunctionName, float ExecutionTime)
{
    ProfilingResults.Add(FunctionName, ExecutionTime);
    DebugLog(FString::Printf(TEXT("함수 프로파일: %s - %.3fms"), *FunctionName, ExecutionTime * 1000.0f), 
             EDebugLogLevel::Log, EDebugCategory::Performance);
}

float UDebugSystem::GetProfilingTime(const FString& ProfileName) const
{
    const float* Result = ProfilingResults.Find(ProfileName);
    return Result ? *Result : -1.0f;
}

void UDebugSystem::PrintProfilingResults()
{
    DebugLog(TEXT("=== 프로파일링 결과 ==="), EDebugLogLevel::Log, EDebugCategory::Performance);
    
    if (ProfilingResults.Num() == 0)
    {
        DebugLog(TEXT("프로파일링 결과가 없습니다"), EDebugLogLevel::Log, EDebugCategory::Performance);
        return;
    }
    
    // 시간순으로 정렬
    TArray<TPair<FString, float>> SortedResults;
    for (const auto& Pair : ProfilingResults)
    {
        SortedResults.Add(TPair<FString, float>(Pair.Key, Pair.Value));
    }
    
    SortedResults.Sort([](const TPair<FString, float>& A, const TPair<FString, float>& B) {
        return A.Value > B.Value; // 내림차순
    });
    
    for (const auto& Pair : SortedResults)
    {
        DebugLog(FString::Printf(TEXT("  %s: %.3fms"), *Pair.Key, Pair.Value * 1000.0f), 
                 EDebugLogLevel::Log, EDebugCategory::Performance);
    }
}

bool UDebugSystem::ExecuteDebugCommand(const FString& Command)
{
    if (Command.IsEmpty())
    {
        return false;
    }
    
    const TArray<FString> Args = ParseCommand(Command);
    if (Args.Num() == 0)
    {
        return false;
    }
    
    const FString CommandName = Args[0].ToLower();
    bool bSuccess = false;
    
    // 내장 명령어 처리
    if (CommandName == TEXT("help"))
    {
        bSuccess = ExecuteHelpCommand(Args);
    }
    else if (CommandName == TEXT("clear"))
    {
        bSuccess = ExecuteClearCommand(Args);
    }
    else if (CommandName == TEXT("listactors"))
    {
        bSuccess = ExecuteListActorsCommand(Args);
    }
    else if (CommandName == TEXT("memory"))
    {
        bSuccess = ExecuteMemoryCommand(Args);
    }
    else if (CommandName == TEXT("performance"))
    {
        bSuccess = ExecutePerformanceCommand(Args);
    }
    else if (CommandName == TEXT("teleport"))
    {
        bSuccess = ExecuteTeleportCommand(Args);
    }
    else if (CommandName == TEXT("spawn"))
    {
        bSuccess = ExecuteSpawnCommand(Args);
    }
    else if (CommandName == TEXT("destroy"))
    {
        bSuccess = ExecuteDestroyCommand(Args);
    }
    else if (CommandName == TEXT("timescale"))
    {
        bSuccess = ExecuteTimeScaleCommand(Args);
    }
    else if (CommandName == TEXT("quit"))
    {
        bSuccess = ExecuteQuitCommand(Args);
    }
    else
    {
        DebugLogWarning(FString::Printf(TEXT("알 수 없는 명령어: %s"), *CommandName), EDebugCategory::General);
        DebugLog(TEXT("'help' 명령어로 사용 가능한 명령어를 확인하세요"), EDebugLogLevel::Log, EDebugCategory::General);
    }
    
    OnDebugCommandExecuted.Broadcast(CommandName, bSuccess);
    return bSuccess;
}

void UDebugSystem::RegisterDebugCommand(const FString& CommandName, const FString& Description, const FString& Usage, EDebugCategory Category)
{
    // 중복 명령어 체크
    for (const FDebugCommand& Cmd : RegisteredCommands)
    {
        if (Cmd.CommandName.Equals(CommandName, ESearchCase::IgnoreCase))
        {
            DebugLogWarning(FString::Printf(TEXT("명령어가 이미 등록되어 있습니다: %s"), *CommandName), EDebugCategory::General);
            return;
        }
    }
    
    RegisteredCommands.Add(FDebugCommand(CommandName, Description, Usage, Category));
    DebugLog(FString::Printf(TEXT("새 명령어 등록됨: %s"), *CommandName), EDebugLogLevel::Log, EDebugCategory::General);
}

TArray<FDebugCommand> UDebugSystem::GetAvailableCommands(EDebugCategory Category) const
{
    if (Category == EDebugCategory::General)
    {
        return RegisteredCommands; // 모든 명령어 반환
    }
    
    TArray<FDebugCommand> FilteredCommands;
    for (const FDebugCommand& Cmd : RegisteredCommands)
    {
        if (Cmd.Category == Category)
        {
            FilteredCommands.Add(Cmd);
        }
    }
    
    return FilteredCommands;
}

void UDebugSystem::ShowCommandHelp(const FString& CommandName)
{
    if (CommandName.IsEmpty())
    {
        DebugLog(TEXT("=== 사용 가능한 명령어 ==="), EDebugLogLevel::Log, EDebugCategory::General);
        for (const FDebugCommand& Cmd : RegisteredCommands)
        {
            DebugLog(FString::Printf(TEXT("%s - %s"), *Cmd.CommandName, *Cmd.Description), 
                     EDebugLogLevel::Log, EDebugCategory::General);
        }
    }
    else
    {
        for (const FDebugCommand& Cmd : RegisteredCommands)
        {
            if (Cmd.CommandName.Equals(CommandName, ESearchCase::IgnoreCase))
            {
                DebugLog(FString::Printf(TEXT("=== %s ==="), *Cmd.CommandName), EDebugLogLevel::Log, EDebugCategory::General);
                DebugLog(FString::Printf(TEXT("설명: %s"), *Cmd.Description), EDebugLogLevel::Log, EDebugCategory::General);
                DebugLog(FString::Printf(TEXT("사용법: %s"), *Cmd.Usage), EDebugLogLevel::Log, EDebugCategory::General);
                DebugLog(FString::Printf(TEXT("카테고리: %s"), *GetCategoryString(Cmd.Category)), EDebugLogLevel::Log, EDebugCategory::General);
                return;
            }
        }
        
        DebugLogWarning(FString::Printf(TEXT("명령어를 찾을 수 없습니다: %s"), *CommandName), EDebugCategory::General);
    }
}

void UDebugSystem::UpdateDebugSettings(const FDebugSettings& NewSettings)
{
    DebugSettings = NewSettings;
    DebugLog(TEXT("디버그 설정이 업데이트되었습니다"), EDebugLogLevel::Log, EDebugCategory::General);
}

void UDebugSystem::EnableCategory(EDebugCategory Category, bool bEnable)
{
    if (bEnable)
    {
        DebugSettings.EnabledCategories.AddUnique(Category);
    }
    else
    {
        DebugSettings.EnabledCategories.Remove(Category);
    }
    
    const FString CategoryStr = GetCategoryString(Category);
    DebugLog(FString::Printf(TEXT("카테고리 %s %s"), *CategoryStr, bEnable ? TEXT("활성화됨") : TEXT("비활성화됨")), 
             EDebugLogLevel::Log, EDebugCategory::General);
}

bool UDebugSystem::IsCategoryEnabled(EDebugCategory Category) const
{
    return DebugSettings.EnabledCategories.Contains(Category);
}

void UDebugSystem::PrintSystemInfo()
{
    const FString SystemInfo = CollectSystemInfo();
    DebugLog(SystemInfo, EDebugLogLevel::Log, EDebugCategory::General);
}

void UDebugSystem::PrintMemoryInfo()
{
    const FString MemoryInfo = CollectMemoryInfo();
    DebugLog(MemoryInfo, EDebugLogLevel::Log, EDebugCategory::Performance);
}

void UDebugSystem::PrintActorInfo()
{
    const FString ActorInfo = CollectActorInfo();
    DebugLog(ActorInfo, EDebugLogLevel::Log, EDebugCategory::General);
}

void UDebugSystem::SaveDebugSnapshot(const FString& FileName)
{
    const FString SnapshotFileName = FileName.IsEmpty() ? 
        FString::Printf(TEXT("DebugSnapshot_%s.txt"), *FDateTime::Now().ToString()) : 
        FileName;
        
    const FString FilePath = FPaths::ProjectSavedDir() + TEXT("Debug/") + SnapshotFileName;
    
    FString SnapshotContent;
    SnapshotContent += TEXT("=== 디버그 스냅샷 ===\n");
    SnapshotContent += FString::Printf(TEXT("생성 시간: %s\n\n"), *FDateTime::Now().ToString());
    SnapshotContent += CollectSystemInfo() + TEXT("\n\n");
    SnapshotContent += CollectMemoryInfo() + TEXT("\n\n");
    SnapshotContent += CollectActorInfo() + TEXT("\n\n");
    
    // 프로파일링 결과 추가
    if (ProfilingResults.Num() > 0)
    {
        SnapshotContent += TEXT("=== 프로파일링 결과 ===\n");
        for (const auto& Pair : ProfilingResults)
        {
            SnapshotContent += FString::Printf(TEXT("%s: %.3fms\n"), *Pair.Key, Pair.Value * 1000.0f);
        }
    }
    
    if (FFileHelper::SaveStringToFile(SnapshotContent, *FilePath))
    {
        DebugLog(FString::Printf(TEXT("디버그 스냅샷 저장됨: %s"), *FilePath), EDebugLogLevel::Log, EDebugCategory::General);
    }
    else
    {
        DebugLogError(FString::Printf(TEXT("스냅샷 저장 실패: %s"), *FilePath), EDebugCategory::General);
    }
}

void UDebugSystem::RegisterBuiltInCommands()
{
    RegisteredCommands.Empty();
    
    RegisteredCommands.Add(FDebugCommand(TEXT("help"), TEXT("사용 가능한 명령어 목록 표시"), TEXT("help [command_name]"), EDebugCategory::General));
    RegisteredCommands.Add(FDebugCommand(TEXT("clear"), TEXT("화면 메시지 정리"), TEXT("clear"), EDebugCategory::General));
    RegisteredCommands.Add(FDebugCommand(TEXT("listactors"), TEXT("레벨의 모든 액터 나열"), TEXT("listactors [class_name]"), EDebugCategory::General));
    RegisteredCommands.Add(FDebugCommand(TEXT("memory"), TEXT("메모리 사용량 표시"), TEXT("memory"), EDebugCategory::Performance));
    RegisteredCommands.Add(FDebugCommand(TEXT("performance"), TEXT("성능 정보 표시"), TEXT("performance"), EDebugCategory::Performance));
    RegisteredCommands.Add(FDebugCommand(TEXT("teleport"), TEXT("플레이어 텔레포트"), TEXT("teleport x y z"), EDebugCategory::Gameplay));
    RegisteredCommands.Add(FDebugCommand(TEXT("spawn"), TEXT("액터 생성"), TEXT("spawn class_name"), EDebugCategory::Gameplay));
    RegisteredCommands.Add(FDebugCommand(TEXT("destroy"), TEXT("액터 제거"), TEXT("destroy actor_name"), EDebugCategory::Gameplay));
    RegisteredCommands.Add(FDebugCommand(TEXT("timescale"), TEXT("시간 배율 조정"), TEXT("timescale value"), EDebugCategory::Gameplay));
    RegisteredCommands.Add(FDebugCommand(TEXT("quit"), TEXT("게임 종료"), TEXT("quit"), EDebugCategory::General));
}

// 내장 명령어 구현들
bool UDebugSystem::ExecuteHelpCommand(const TArray<FString>& Args)
{
    const FString CommandName = (Args.Num() > 1) ? Args[1] : TEXT("");
    ShowCommandHelp(CommandName);
    return true;
}

bool UDebugSystem::ExecuteClearCommand(const TArray<FString>& Args)
{
    OnScreenMessages.Empty();
    MessageCounter = 0;
    DebugLog(TEXT("화면 메시지가 정리되었습니다"), EDebugLogLevel::Log, EDebugCategory::General);
    return true;
}

bool UDebugSystem::ExecuteListActorsCommand(const TArray<FString>& Args)
{
    PrintActorInfo();
    return true;
}

bool UDebugSystem::ExecuteMemoryCommand(const TArray<FString>& Args)
{
    PrintMemoryInfo();
    return true;
}

bool UDebugSystem::ExecutePerformanceCommand(const TArray<FString>& Args)
{
    PrintProfilingResults();
    return true;
}

bool UDebugSystem::ExecuteTeleportCommand(const TArray<FString>& Args)
{
    if (Args.Num() < 4)
    {
        DebugLogWarning(TEXT("사용법: teleport x y z"), EDebugCategory::Gameplay);
        return false;
    }
    
    const float X = FCString::Atof(*Args[1]);
    const float Y = FCString::Atof(*Args[2]);
    const float Z = FCString::Atof(*Args[3]);
    const FVector Location(X, Y, Z);
    
    UWorld* World = GetWorld();
    if (World && World->GetFirstPlayerController())
    {
        APawn* PlayerPawn = World->GetFirstPlayerController()->GetPawn();
        if (PlayerPawn)
        {
            PlayerPawn->SetActorLocation(Location);
            DebugLog(FString::Printf(TEXT("플레이어가 %s로 텔레포트되었습니다"), *Location.ToString()), 
                     EDebugLogLevel::Log, EDebugCategory::Gameplay);
            return true;
        }
    }
    
    DebugLogError(TEXT("플레이어를 찾을 수 없습니다"), EDebugCategory::Gameplay);
    return false;
}

bool UDebugSystem::ExecuteSpawnCommand(const TArray<FString>& Args)
{
    if (Args.Num() < 2)
    {
        DebugLogWarning(TEXT("사용법: spawn class_name"), EDebugCategory::Gameplay);
        return false;
    }
    
    // TODO: 실제 생성 로직 구현 필요
    // 일단 시도만 로그로 남김
    DebugLog(FString::Printf(TEXT("spawn attempt: %s"), *Args[1]), EDebugLogLevel::Log, EDebugCategory::Gameplay);
    return true;
}

bool UDebugSystem::ExecuteDestroyCommand(const TArray<FString>& Args)
{
    if (Args.Num() < 2) return false;
    
    // NOTE: 액터 이름으로 찾는 기능 구현 필요
    DebugLog(FString::Printf(TEXT("destroy %s - not implemented yet"), *Args[1]), EDebugLogLevel::Warning, EDebugCategory::Gameplay);
    return false;  // 아직 구현 안됨
}

bool UDebugSystem::ExecuteTimeScaleCommand(const TArray<FString>& Args)
{
    if (Args.Num() < 2)
    {
        DebugLogWarning(TEXT("사용법: timescale value"), EDebugCategory::Gameplay);
        return false;
    }
    
    const float TimeScale = FCString::Atof(*Args[1]);
    UWorld* World = GetWorld();
    if (World)
    {
        World->GetWorldSettings()->SetTimeDilation(TimeScale);
        DebugLog(FString::Printf(TEXT("시간 배율이 %.2f로 설정되었습니다"), TimeScale), 
                 EDebugLogLevel::Log, EDebugCategory::Gameplay);
        return true;
    }
    
    return false;
}

bool UDebugSystem::ExecuteQuitCommand(const TArray<FString>& Args)
{
    DebugLog(TEXT("게임을 종료합니다"), EDebugLogLevel::Log, EDebugCategory::General);
    FPlatformMisc::RequestExit(false);
    return true;
}

void UDebugSystem::WriteToLogFile(const FString& Message)
{
    CurrentLogContent += Message + TEXT("\n");
    
    // 주기적으로 파일에 쓰기 (버퍼링)
    if (CurrentLogContent.Len() > 10000) // 10KB 정도마다
    {
        FFileHelper::SaveStringToFile(CurrentLogContent, *LogFilePath, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
        CurrentLogContent.Empty();
    }
}

void UDebugSystem::AddOnScreenMessage(const FString& Message, const FColor& Color)
{
    if (!GEngine)
    {
        return;
    }
    
    GEngine->AddOnScreenDebugMessage(MessageCounter++, DebugSettings.OnScreenLogDuration, Color, Message);
    
    OnScreenMessages.Add(Message);
    CleanupOldMessages();
}

void UDebugSystem::CleanupOldMessages()
{
    while (OnScreenMessages.Num() > DebugSettings.MaxOnScreenMessages)
    {
        OnScreenMessages.RemoveAt(0);
    }
}

FColor UDebugSystem::GetColorForLogLevel(EDebugLogLevel InLogLevel) const
{
    switch (InLogLevel)
    {
        case EDebugLogLevel::Verbose: return FColor::Silver;
        case EDebugLogLevel::Log: return FColor::White;
        case EDebugLogLevel::Warning: return FColor::Yellow;
        case EDebugLogLevel::Error: return FColor::Red;
        case EDebugLogLevel::Fatal: return FColor::Magenta;
        default: return FColor::White;
    }
}

FString UDebugSystem::GetLogLevelString(EDebugLogLevel InLogLevel) const
{
    return UEnum::GetValueAsString(InLogLevel).Replace(TEXT("EDebugLogLevel::"), TEXT(""));
}

FString UDebugSystem::GetCategoryString(EDebugCategory Category) const
{
    return UEnum::GetValueAsString(Category).Replace(TEXT("EDebugCategory::"), TEXT(""));
}

TArray<FString> UDebugSystem::ParseCommand(const FString& Command) const
{
    TArray<FString> Args;
    Command.ParseIntoArray(Args, TEXT(" "), true);
    return Args;
}

FString UDebugSystem::CollectSystemInfo() const
{
    FString Info;
    Info += TEXT("=== 시스템 정보 ===\n");
    Info += FString::Printf(TEXT("언리얼 엔진 버전: %s\n"), *FEngineVersion::Current().ToString());
    Info += FString::Printf(TEXT("플랫폼: %hs\n"), FPlatformProperties::PlatformName());
    Info += FString::Printf(TEXT("빌드 구성: %s\n"), 
        #if UE_BUILD_DEBUG
            TEXT("Debug")
        #elif UE_BUILD_DEVELOPMENT
            TEXT("Development")
        #elif UE_BUILD_SHIPPING
            TEXT("Shipping")
        #else
            TEXT("Unknown")
        #endif
    );
    
    return Info;
}

FString UDebugSystem::CollectMemoryInfo() const
{
    const FPlatformMemoryStats MemStats = FPlatformMemory::GetStats();
    
    FString Info;
    Info += TEXT("=== 메모리 정보 ===\n");
    Info += FString::Printf(TEXT("사용 중인 물리 메모리: %.1f MB\n"), MemStats.UsedPhysical / (1024.0f * 1024.0f));
    Info += FString::Printf(TEXT("사용 가능한 물리 메모리: %.1f MB\n"), MemStats.AvailablePhysical / (1024.0f * 1024.0f));
    Info += FString::Printf(TEXT("총 물리 메모리: %.1f MB\n"), MemStats.TotalPhysical / (1024.0f * 1024.0f));
    
    return Info;
}

FString UDebugSystem::CollectActorInfo() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return TEXT("월드를 찾을 수 없습니다");
    }
    
    int32 ActorCount = 0;
    TMap<UClass*, int32> ActorClassCounts;
    
    for (TActorIterator<AActor> ActorItr(World); ActorItr; ++ActorItr)
    {
        AActor* Actor = *ActorItr;
        if (Actor && !Actor->IsActorBeingDestroyed())
        {
            ActorCount++;
            UClass* ActorClass = Actor->GetClass();
            ActorClassCounts.FindOrAdd(ActorClass)++;
        }
    }
    
    FString Info;
    Info += TEXT("=== 액터 정보 ===\n");
    Info += FString::Printf(TEXT("총 액터 수: %d\n"), ActorCount);
    Info += TEXT("클래스별 액터 수:\n");
    
    for (const auto& Pair : ActorClassCounts)
    {
        Info += FString::Printf(TEXT("  %s: %d\n"), *Pair.Key->GetName(), Pair.Value);
    }
    
    return Info;
}