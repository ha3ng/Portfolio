#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/Engine.h"
#include "AdvancedGameMode.generated.h"

class APlayerController;
class APawn;
class APlayerState;
class AGameStateBase;

/**
 * 게임 상태를 정의하는 열거형
 */
UENUM(BlueprintType)
enum class EGameState : uint8
{
    WaitingToStart      UMETA(DisplayName = "시작 대기"),
    InProgress          UMETA(DisplayName = "진행 중"),
    Paused              UMETA(DisplayName = "일시정지"),
    GameOver            UMETA(DisplayName = "게임 종료"),
    Victory             UMETA(DisplayName = "승리"),
    Defeat              UMETA(DisplayName = "패배")
};

/**
 * 난이도 설정을 정의하는 열거형
 */
UENUM(BlueprintType)
enum class EGameDifficulty : uint8
{
    Easy        UMETA(DisplayName = "쉬움"),
    Normal      UMETA(DisplayName = "보통"),
    Hard        UMETA(DisplayName = "어려움"),
    Expert      UMETA(DisplayName = "전문가")
};

/**
 * 게임 설정을 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FGameSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Game Settings")
    EGameDifficulty Difficulty;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Game Settings")
    int32 MaxPlayers;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Game Settings")
    float GameTimeLimit;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Game Settings")
    bool bAllowSpectators;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Game Settings")
    bool bAllowCheats;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Game Settings")
    FString GameVersion;

    FGameSettings()
    {
        Difficulty = EGameDifficulty::Normal;
        MaxPlayers = 4;
        GameTimeLimit = 600.0f; // 10분
        bAllowSpectators = true;
        bAllowCheats = false;
        GameVersion = TEXT("1.0.0");
    }
};

/**
 * 플레이어 통계를 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FPlayerStats
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "Player Stats")
    int32 Score;

    UPROPERTY(BlueprintReadWrite, Category = "Player Stats")
    int32 Kills;

    UPROPERTY(BlueprintReadWrite, Category = "Player Stats")
    int32 Deaths;

    UPROPERTY(BlueprintReadWrite, Category = "Player Stats")
    float PlayTime;

    UPROPERTY(BlueprintReadWrite, Category = "Player Stats")
    int32 ItemsCollected;

    FPlayerStats()
    {
        Score = 0;
        Kills = 0;
        Deaths = 0;
        PlayTime = 0.0f;
        ItemsCollected = 0;
    }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameStateChanged, EGameState, NewGameState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerJoined, APlayerController*, PlayerController, int32, PlayerIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerLeft, APlayerController*, PlayerController, int32, PlayerIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGameTimeUpdate, float, RemainingTime);

/**
 * 게임 모드 클래스
 * 복잡한 게임 로직과 상태 관리를 제공하는 게임 모드
 */
UCLASS()
class PORTFOLIO_API AAdvancedGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AAdvancedGameMode();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
    virtual void Tick(float DeltaTime) override;

    // 게임모드 오버라이드
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    virtual bool CanSpectate_Implementation(APlayerController* Viewer, APlayerState* ViewTarget) override;
    // 게임 상태 핸들링 (GameModeBase에는 이런 함수들이 없으므로 제거)

    // 게임 상태 관리
    UFUNCTION(BlueprintCallable, Category = "Game State")
    void SetGameState(EGameState NewGameState);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Game State")
    EGameState GetCurrentGameState() const { return CurrentGameState; }

    // 게임 제어
    UFUNCTION(BlueprintCallable, Category = "Game Control")
    void StartGame();

    UFUNCTION(BlueprintCallable, Category = "Game Control")
    void EndGame(bool bVictory = false);

    UFUNCTION(BlueprintCallable, Category = "Game Control")
    void PauseGame();

    UFUNCTION(BlueprintCallable, Category = "Game Control")
    void ResumeGame();

    UFUNCTION(BlueprintCallable, Category = "Game Control")
    void RestartGame();

    // 플레이어 관리
    UFUNCTION(BlueprintCallable, Category = "Player Management")
    int32 GetPlayerCount() const;

    UFUNCTION(BlueprintCallable, Category = "Player Management")
    TArray<APlayerController*> GetAllPlayerControllers() const;

    UFUNCTION(BlueprintCallable, Category = "Player Management")
    void KickPlayer(APlayerController* PlayerToKick, const FString& Reason = TEXT(""));

    // 점수 시스템
    UFUNCTION(BlueprintCallable, Category = "Score System")
    void AddScore(APlayerController* PlayerController, int32 Points);

    UFUNCTION(BlueprintCallable, Category = "Score System")
    void AddKill(APlayerController* PlayerController);

    UFUNCTION(BlueprintCallable, Category = "Score System")
    void AddDeath(APlayerController* PlayerController);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Score System")
    FPlayerStats GetPlayerStats(APlayerController* PlayerController) const;

    // 게임 설정
    UFUNCTION(BlueprintCallable, Category = "Game Settings")
    void UpdateGameSettings(const FGameSettings& NewSettings);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Game Settings")
    FGameSettings GetGameSettings() const { return GameSettings; }

    // 시간 관리
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Time Management")
    float GetRemainingGameTime() const;

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Time Management")
    float GetElapsedGameTime() const;

    UFUNCTION(BlueprintCallable, Category = "Time Management")
    void AddGameTime(float AdditionalTime);

    // 디버그 기능
    UFUNCTION(BlueprintCallable, Category = "Debug")
    void SetDebugMode(bool bNewDebugMode) { bDebugMode = bNewDebugMode; }

    UFUNCTION(BlueprintCallable, Category = "Debug")
    void PrintGameModeStatus() const;

    // 치트 시스템
    UFUNCTION(BlueprintCallable, Category = "Cheats")
    void EnableCheats(bool bEnable);

    UFUNCTION(BlueprintCallable, Category = "Cheats")
    bool ExecuteCheat(const FString& CheatCommand, APlayerController* PlayerController);

    // 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "Game Events")
    FOnGameStateChanged OnGameStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "Game Events")
    FOnPlayerJoined OnPlayerJoined;

    UPROPERTY(BlueprintAssignable, Category = "Game Events")
    FOnPlayerLeft OnPlayerLeft;

    UPROPERTY(BlueprintAssignable, Category = "Game Events")
    FOnGameTimeUpdate OnGameTimeUpdate;

protected:
    // 게임 설정
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Game Settings")
    FGameSettings GameSettings;

    // 현재 게임 상태
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game State")
    EGameState CurrentGameState;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game State")
    EGameState PreviousGameState;

    // 시간 관리
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Time Management")
    float GameStartTime;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Time Management")
    float GameEndTime;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Time Management")
    float PauseStartTime;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Time Management")
    float TotalPauseTime;

    // 플레이어 관리
    UPROPERTY()
    TArray<APlayerController*> ConnectedPlayers;

    UPROPERTY()
    TMap<APlayerController*, FPlayerStats> PlayerStatistics;

    // 디버그 모드
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug")
    bool bDebugMode;

private:
    // 타이머 핸들들
    FTimerHandle GameTimeTimerHandle;
    FTimerHandle StatUpdateTimerHandle;

    // 내부 로직 함수들
    void UpdateGameLogic(float DeltaTime);
    void UpdatePlayerStatistics();
    void HandleGameTimeLimit();
    void BroadcastTimeUpdate();
    
    // 플레이어 관리 헬퍼 함수들
    int32 GetNextAvailablePlayerIndex() const;
    void InitializePlayerStats(APlayerController* PlayerController);
    void CleanupPlayerData(APlayerController* PlayerController);

    // 치트 명령어 처리
    bool ProcessCheatCommand(const FString& Command, APlayerController* PlayerController);
    
    // 게임 상태 검증
    bool ValidateGameStateTransition(EGameState FromState, EGameState ToState) const;
    
    // 성능 모니터링
    void MonitorPerformance() const;
};