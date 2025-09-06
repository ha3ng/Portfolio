#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/Engine.h"
#include "DrawDebugHelpers.h"
#include "DebugSystem.generated.h"

class AActor;
class UActorComponent;

// 디버그 메시지 필터링용 카테고리
UENUM(BlueprintType)
enum class EDebugCategory : uint8
{
    General         UMETA(DisplayName = "일반"),
    Performance     UMETA(DisplayName = "성능"),
    AI              UMETA(DisplayName = "AI"),
    Physics         UMETA(DisplayName = "물리"),
    Networking      UMETA(DisplayName = "네트워킹"),
    Audio           UMETA(DisplayName = "오디오"),
    Animation       UMETA(DisplayName = "애니메이션"),
    UI              UMETA(DisplayName = "UI"),
    Gameplay        UMETA(DisplayName = "게임플레이"),
    Custom          UMETA(DisplayName = "커스텀")
};

// 로그 레벨
UENUM(BlueprintType)
enum class EDebugLogLevel : uint8
{
    Verbose         UMETA(DisplayName = "상세"),
    Log             UMETA(DisplayName = "로그"),
    Warning         UMETA(DisplayName = "경고"),
    Error           UMETA(DisplayName = "오류"),
    Fatal           UMETA(DisplayName = "치명적")
};

// 디버그 설정
USTRUCT(BlueprintType)
struct PORTFOLIO_API FDebugSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug Settings")
    bool bEnableOnScreenLogging;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug Settings")
    bool bEnableFileLogging;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug Settings")
    bool bEnableDrawDebug;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug Settings")
    float OnScreenLogDuration;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug Settings")
    int32 MaxOnScreenMessages;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug Settings")
    EDebugLogLevel MinLogLevel;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug Settings")
    TArray<EDebugCategory> EnabledCategories;

    FDebugSettings()
    {
        bEnableOnScreenLogging = true;
        bEnableFileLogging = true;
        bEnableDrawDebug = true;
        OnScreenLogDuration = 5.0f;
        MaxOnScreenMessages = 20;
        MinLogLevel = EDebugLogLevel::Log;
        EnabledCategories = { EDebugCategory::General };
    }
};

/**
 * 디버그 명령어 정보를 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FDebugCommand
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Debug Command")
    FString CommandName;

    UPROPERTY(BlueprintReadOnly, Category = "Debug Command")
    FString Description;

    UPROPERTY(BlueprintReadOnly, Category = "Debug Command")
    FString Usage;

    UPROPERTY(BlueprintReadOnly, Category = "Debug Command")
    EDebugCategory Category;

    FDebugCommand()
    {
        Category = EDebugCategory::General;
    }

    FDebugCommand(const FString& InName, const FString& InDescription, const FString& InUsage, EDebugCategory InCategory)
        : CommandName(InName), Description(InDescription), Usage(InUsage), Category(InCategory)
    {
    }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnDebugMessage, EDebugLogLevel, InLogLevel, EDebugCategory, Category, const FString&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDebugCommandExecuted, const FString&, CommandName, bool, bSuccess);

/**
 * 디버깅 시스템
 * 개발 및 디버깅을 위한 포괄적인 도구 모음을 제공하는 시스템
 */
UCLASS()
class PORTFOLIO_API UDebugSystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UDebugSystem();

    // USubsystem 인터페이스
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // 디버그 로깅
    UFUNCTION(BlueprintCallable, Category = "Debug Logging")
    void DebugLog(const FString& Message, EDebugLogLevel LogLevel = EDebugLogLevel::Log, EDebugCategory Category = EDebugCategory::General);

    UFUNCTION(BlueprintCallable, Category = "Debug Logging")
    void DebugLogWarning(const FString& Message, EDebugCategory Category = EDebugCategory::General);

    UFUNCTION(BlueprintCallable, Category = "Debug Logging")
    void DebugLogError(const FString& Message, EDebugCategory Category = EDebugCategory::General);

    // 화면 디버그 드로잉
    UFUNCTION(BlueprintCallable, Category = "Debug Drawing")
    void DrawDebugSphere(const FVector& Center, float Radius, const FColor& Color = FColor::Red, float Duration = -1.0f);

    UFUNCTION(BlueprintCallable, Category = "Debug Drawing")
    void DrawDebugBox(const FVector& Center, const FVector& Extent, const FColor& Color = FColor::Green, float Duration = -1.0f);

    UFUNCTION(BlueprintCallable, Category = "Debug Drawing")
    void DrawDebugLine(const FVector& Start, const FVector& End, const FColor& Color = FColor::Blue, float Duration = -1.0f);

    UFUNCTION(BlueprintCallable, Category = "Debug Drawing")
    void DrawDebugString(const FVector& Location, const FString& Text, const FColor& Color = FColor::White, float Duration = -1.0f);

    UFUNCTION(BlueprintCallable, Category = "Debug Drawing")
    void DrawDebugCone(const FVector& Origin, const FVector& Direction, float Length, float AngleWidth, float AngleHeight, const FColor& Color = FColor::Yellow, float Duration = -1.0f);

    // 액터/컴포넌트 디버깅
    UFUNCTION(BlueprintCallable, Category = "Debug Actor")
    void DebugActor(AActor* Actor, bool bDetailed = false);

    UFUNCTION(BlueprintCallable, Category = "Debug Actor")
    void DebugComponent(UActorComponent* Component);

    UFUNCTION(BlueprintCallable, Category = "Debug Actor")
    void DebugActorsInRadius(const FVector& Center, float Radius, TSubclassOf<AActor> ActorClass = nullptr);

    // 프로파일링 도구
    UFUNCTION(BlueprintCallable, Category = "Debug Profiling")
    void StartProfiling(const FString& ProfileName);

    UFUNCTION(BlueprintCallable, Category = "Debug Profiling")
    void StopProfiling(const FString& ProfileName);

    UFUNCTION(BlueprintCallable, Category = "Debug Profiling")
    void ProfileFunction(const FString& FunctionName, float ExecutionTime);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Debug Profiling")
    float GetProfilingTime(const FString& ProfileName) const;

    UFUNCTION(BlueprintCallable, Category = "Debug Profiling")
    void PrintProfilingResults();

    // 디버그 명령어 시스템
    UFUNCTION(BlueprintCallable, Category = "Debug Commands")
    bool ExecuteDebugCommand(const FString& Command);

    UFUNCTION(BlueprintCallable, Category = "Debug Commands")
    void RegisterDebugCommand(const FString& CommandName, const FString& Description, const FString& Usage, EDebugCategory Category = EDebugCategory::Custom);

    UFUNCTION(BlueprintCallable, Category = "Debug Commands")
    TArray<FDebugCommand> GetAvailableCommands(EDebugCategory Category = EDebugCategory::General) const;

    UFUNCTION(BlueprintCallable, Category = "Debug Commands")
    void ShowCommandHelp(const FString& CommandName = TEXT(""));

    // 설정 관리
    UFUNCTION(BlueprintCallable, Category = "Debug Settings")
    void UpdateDebugSettings(const FDebugSettings& NewSettings);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Debug Settings")
    FDebugSettings GetDebugSettings() const { return DebugSettings; }

    UFUNCTION(BlueprintCallable, Category = "Debug Settings")
    void EnableCategory(EDebugCategory Category, bool bEnable);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Debug Settings")
    bool IsCategoryEnabled(EDebugCategory Category) const;

    // 디버그 정보 출력
    UFUNCTION(BlueprintCallable, Category = "Debug Info")
    void PrintSystemInfo();

    UFUNCTION(BlueprintCallable, Category = "Debug Info")
    void PrintMemoryInfo();

    UFUNCTION(BlueprintCallable, Category = "Debug Info")
    void PrintActorInfo();

    UFUNCTION(BlueprintCallable, Category = "Debug Info")
    void SaveDebugSnapshot(const FString& FileName = TEXT(""));

    // 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "Debug Events")
    FOnDebugMessage OnDebugMessage;

    UPROPERTY(BlueprintAssignable, Category = "Debug Events")
    FOnDebugCommandExecuted OnDebugCommandExecuted;

protected:
    // 디버그 설정
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug Settings")
    FDebugSettings DebugSettings;

    // 등록된 디버그 명령어들
    UPROPERTY()
    TArray<FDebugCommand> RegisteredCommands;

    // 프로파일링 데이터
    UPROPERTY()
    TMap<FString, float> ProfilingStartTimes;

    UPROPERTY()
    TMap<FString, float> ProfilingResults;

private:
    // 로그 파일 관리
    FString LogFilePath;
    FString CurrentLogContent;

    // 화면 메시지 관리
    TArray<FString> OnScreenMessages;
    int32 MessageCounter;

    // 내장 명령어 등록
    void RegisterBuiltInCommands();

    // 명령어 실행 함수들
    bool ExecuteHelpCommand(const TArray<FString>& Args);
    bool ExecuteClearCommand(const TArray<FString>& Args);
    bool ExecuteListActorsCommand(const TArray<FString>& Args);
    bool ExecuteMemoryCommand(const TArray<FString>& Args);
    bool ExecutePerformanceCommand(const TArray<FString>& Args);
    bool ExecuteTeleportCommand(const TArray<FString>& Args);
    bool ExecuteSpawnCommand(const TArray<FString>& Args);
    bool ExecuteDestroyCommand(const TArray<FString>& Args);
    bool ExecuteTimeScaleCommand(const TArray<FString>& Args);
    bool ExecuteQuitCommand(const TArray<FString>& Args);

    // 로그 관리
    void WriteToLogFile(const FString& Message);
    void AddOnScreenMessage(const FString& Message, const FColor& Color);
    void CleanupOldMessages();

    // 유틸리티 함수들
    FColor GetColorForLogLevel(EDebugLogLevel InLogLevel) const;
    FString GetLogLevelString(EDebugLogLevel InLogLevel) const;
    FString GetCategoryString(EDebugCategory Category) const;
    TArray<FString> ParseCommand(const FString& Command) const;

    // 시스템 정보 수집
    FString CollectSystemInfo() const;
    FString CollectMemoryInfo() const;
    FString CollectActorInfo() const;
};