#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/Engine.h"
#include "PerformanceManager.generated.h"

/**
 * 성능 경고 레벨을 정의하는 열거형
 */
UENUM(BlueprintType)
enum class EPerformanceWarningLevel : uint8
{
    None        UMETA(DisplayName = "없음"),
    Low         UMETA(DisplayName = "낮음"),
    Medium      UMETA(DisplayName = "중간"),
    High        UMETA(DisplayName = "높음"),
    Critical    UMETA(DisplayName = "심각")
};

/**
 * 성능 메트릭을 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FPerformanceMetrics
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    float FrameTime; // 밀리초

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    float FPS;

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    float GameThreadTime; // 밀리초

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    float RenderThreadTime; // 밀리초

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    float GPUTime; // 밀리초

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    int32 DrawCalls;

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    int32 Triangles;

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    float MemoryUsageMB;

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    float MemoryAllocatedMB;

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    int32 ActiveActors;

    UPROPERTY(BlueprintReadOnly, Category = "Performance")
    int32 ActiveComponents;

    FPerformanceMetrics()
    {
        FrameTime = 0.0f;
        FPS = 0.0f;
        GameThreadTime = 0.0f;
        RenderThreadTime = 0.0f;
        GPUTime = 0.0f;
        DrawCalls = 0;
        Triangles = 0;
        MemoryUsageMB = 0.0f;
        MemoryAllocatedMB = 0.0f;
        ActiveActors = 0;
        ActiveComponents = 0;
    }
};

/**
 * 성능 설정을 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FPerformanceSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance Settings")
    float TargetFPS;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance Settings")
    float LowFPSThreshold;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance Settings")
    float CriticalFPSThreshold;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance Settings")
    float MaxMemoryUsageMB;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance Settings")
    bool bAutoAdjustQuality;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance Settings")
    bool bEnableGarbageCollection;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance Settings")
    float GCInterval; // 초

    FPerformanceSettings()
    {
        TargetFPS = 60.0f;
        LowFPSThreshold = 30.0f;
        CriticalFPSThreshold = 15.0f;
        MaxMemoryUsageMB = 2048.0f;
        bAutoAdjustQuality = true;
        bEnableGarbageCollection = true;
        GCInterval = 30.0f;
    }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPerformanceWarning, EPerformanceWarningLevel, WarningLevel, const FString&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQualityAdjustment, int32, NewQualityLevel);

/**
 * 성능 관리자 클래스
 * 게임 성능을 모니터링하고 최적화하는 시스템
 */
UCLASS()
class PORTFOLIO_API UPerformanceManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UPerformanceManager();

    // USubsystem 인터페이스
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // 성능 메트릭 수집
    UFUNCTION(BlueprintCallable, Category = "Performance")
    void UpdatePerformanceMetrics();

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Performance")
    FPerformanceMetrics GetCurrentMetrics() const { return CurrentMetrics; }

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Performance")
    FPerformanceMetrics GetAverageMetrics() const;

    // 성능 분석
    UFUNCTION(BlueprintCallable, Category = "Performance")
    EPerformanceWarningLevel AnalyzePerformance();

    UFUNCTION(BlueprintCallable, Category = "Performance")
    TArray<FString> GetPerformanceRecommendations();

    // 자동 품질 조정
    UFUNCTION(BlueprintCallable, Category = "Performance")
    void AdjustQualitySettings(bool bIncrease = false);

    UFUNCTION(BlueprintCallable, Category = "Performance")
    void SetAutomaticQualityAdjustment(bool bEnabled);

    // 메모리 관리
    UFUNCTION(BlueprintCallable, Category = "Memory")
    void ForceGarbageCollection();

    UFUNCTION(BlueprintCallable, Category = "Memory")
    void OptimizeMemoryUsage();

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Memory")
    float GetMemoryUsage() const;

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Memory")
    float GetAvailableMemory() const;

    // 설정 관리
    UFUNCTION(BlueprintCallable, Category = "Performance Settings")
    void UpdatePerformanceSettings(const FPerformanceSettings& NewSettings);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Performance Settings")
    FPerformanceSettings GetPerformanceSettings() const { return PerformanceSettings; }

    // 프로파일링
    UFUNCTION(BlueprintCallable, Category = "Profiling")
    void StartProfiling();

    UFUNCTION(BlueprintCallable, Category = "Profiling")
    void StopProfiling();

    UFUNCTION(BlueprintCallable, Category = "Profiling")
    void SaveProfilingReport(const FString& FileName = TEXT(""));

    // 디버그 기능
    UFUNCTION(BlueprintCallable, Category = "Debug")
    void SetDebugMode(bool bEnabled) { bDebugMode = bEnabled; }

    UFUNCTION(BlueprintCallable, Category = "Debug")
    void PrintDetailedPerformanceInfo() const;

    UFUNCTION(BlueprintCallable, Category = "Debug")
    void ShowPerformanceHUD(bool bShow);

    // 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "Performance Events")
    FOnPerformanceWarning OnPerformanceWarning;

    UPROPERTY(BlueprintAssignable, Category = "Performance Events")
    FOnQualityAdjustment OnQualityAdjustment;

protected:
    // 현재 성능 메트릭
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Performance")
    FPerformanceMetrics CurrentMetrics;

    // 성능 설정
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance Settings")
    FPerformanceSettings PerformanceSettings;

    // 디버그 모드
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug")
    bool bDebugMode;

    // 프로파일링 상태
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Profiling")
    bool bIsProfiling;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Profiling")
    float ProfilingStartTime;

private:
    // 성능 히스토리 (최근 N개 프레임)
    TArray<FPerformanceMetrics> PerformanceHistory;
    static constexpr int32 MAX_HISTORY_SIZE = 300; // 5초간 (60fps 기준)

    // 타이머 핸들
    FTimerHandle MetricsUpdateTimer;
    FTimerHandle GCTimer;
    FTimerHandle QualityTimer;

    // 경고 상태 추적
    EPerformanceWarningLevel LastWarningLevel;
    float LastWarningTime;
    static constexpr float WARNING_COOLDOWN = 5.0f; // 5초

    // 품질 조정 관련
    int32 CurrentQualityLevel;
    float LastQualityAdjustmentTime;
    static constexpr float QUALITY_ADJUSTMENT_COOLDOWN = 10.0f; // 10초

    // 프로파일링 데이터
    TArray<FPerformanceMetrics> ProfilingData;

    // 내부 함수들
    void UpdateMetricsInternal();
    void CollectRenderingMetrics();
    void CollectMemoryMetrics();
    void CollectActorMetrics();

    // 성능 분석 헬퍼
    EPerformanceWarningLevel EvaluateFPSWarning() const;
    EPerformanceWarningLevel EvaluateMemoryWarning() const;
    EPerformanceWarningLevel EvaluateRenderingWarning() const;

    // 자동 최적화
    void PerformAutomaticOptimizations();
    void AdjustGraphicsQuality(int32 Direction); // -1 = 감소, +1 = 증가
    void OptimizeActorCount();
    void OptimizeRenderingSettings();

    // 메모리 최적화 헬퍼
    void CleanupUnusedAssets();
    void CompactMemory();
    void OptimizeTextureMemory();

    // 디버그 헬퍼
    void DisplayPerformanceHUD() const;
    FString GeneratePerformanceReport() const;
    FString GenerateDetailedProfilingReport() const;

    // 유틸리티 함수들
    float CalculateAverageFPS() const;
    float CalculateAverageMemoryUsage() const;
    bool ShouldTriggerGarbageCollection() const;
    bool ShouldAdjustQuality() const;
    FString GenerateWarningMessage(EPerformanceWarningLevel WarningLevel) const;
};