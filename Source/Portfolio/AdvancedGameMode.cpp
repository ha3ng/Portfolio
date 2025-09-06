#include "AdvancedGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

AAdvancedGameMode::AAdvancedGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    
    // 기본 설정 초기화
    CurrentGameState = EGameState::WaitingToStart;
    PreviousGameState = EGameState::WaitingToStart;
    bDebugMode = false;
    
    // 시간 관리 변수 초기화
    GameStartTime = 0.0f;
    GameEndTime = 0.0f;
    PauseStartTime = 0.0f;
    TotalPauseTime = 0.0f;
    
    // 기본 게임 설정
    GameSettings = FGameSettings();
    
    // FIXME: 설정 파일에서 로드해야 함
    MaxPlayersPerTeam = 8;  // 일단 하드코딩
}

void AAdvancedGameMode::BeginPlay()
{
    Super::BeginPlay();
    
    UE_LOG(LogTemp, Log, TEXT("AdvancedGameMode: 게임 시작됨"));
    
    // 주기적 업데이트 타이머 설정
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimer(
            StatUpdateTimerHandle,
            this,
            &AAdvancedGameMode::UpdatePlayerStatistics,
            1.0f, // 1초마다 통계 업데이트
            true
        );
        
        // 게임 시간 브로드캐스트 타이머
        GetWorld()->GetTimerManager().SetTimer(
            GameTimeTimerHandle,
            this,
            &AAdvancedGameMode::BroadcastTimeUpdate,
            1.0f, // 1초마다 시간 업데이트
            true
        );
    }
    
    // 초기 게임 상태 설정
    SetGameState(EGameState::WaitingToStart);
}

void AAdvancedGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // 타이머 정리
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(GameTimeTimerHandle);
        GetWorld()->GetTimerManager().ClearTimer(StatUpdateTimerHandle);
    }
    
    // 연결된 플레이어들 정리
    ConnectedPlayers.Empty();
    PlayerStatistics.Empty();
    
    UE_LOG(LogTemp, Log, TEXT("AdvancedGameMode: 게임 종료됨"));
    
    Super::EndPlay(EndPlayReason);
}

void AAdvancedGameMode::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    
    // 게임 로직 업데이트
    if (CurrentGameState == EGameState::InProgress)
    {
        UpdateGameLogic(DeltaTime);
    }
    
    // 성능 모니터링 (디버그 모드에서만)
    if (bDebugMode)
    {
        MonitorPerformance();
    }
}

void AAdvancedGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);
    
    if (!NewPlayer)
    {
        return;
    }
    
    // 플레이어 목록에 추가
    ConnectedPlayers.AddUnique(NewPlayer);
    
    // 플레이어 통계 초기화
    InitializePlayerStats(NewPlayer);
    
    const int32 PlayerIndex = GetNextAvailablePlayerIndex();
    
    // 델리게이트 브로드캐스트
    OnPlayerJoined.Broadcast(NewPlayer, PlayerIndex);
    
    UE_LOG(LogTemp, Log, TEXT("GameMode: 플레이어 접속됨 - %s (총 %d명)"), 
           *NewPlayer->GetName(), ConnectedPlayers.Num());
    
    // 최대 플레이어 수 체크
    if (ConnectedPlayers.Num() >= GameSettings.MaxPlayers)
    {
        // 자동으로 게임 시작 (설정에 따라)
        if (CurrentGameState == EGameState::WaitingToStart)
        {
            StartGame();
        }
    }
}

void AAdvancedGameMode::Logout(AController* Exiting)
{
    APlayerController* PlayerController = Cast<APlayerController>(Exiting);
    
    if (PlayerController)
    {
        const int32 PlayerIndex = ConnectedPlayers.Find(PlayerController);
        
        // 플레이어 목록에서 제거
        ConnectedPlayers.Remove(PlayerController);
        
        // 플레이어 데이터 정리
        CleanupPlayerData(PlayerController);
        
        // 델리게이트 브로드캐스트
        OnPlayerLeft.Broadcast(PlayerController, PlayerIndex);
        
        UE_LOG(LogTemp, Log, TEXT("GameMode: 플레이어 접속 해제됨 - %s (남은 플레이어: %d명)"), 
               *PlayerController->GetName(), ConnectedPlayers.Num());
    }
    
    Super::Logout(Exiting);
}

bool AAdvancedGameMode::CanSpectate_Implementation(APlayerController* Viewer, APlayerState* ViewTarget)
{
    // 관전자 허용 설정 확인
    if (!GameSettings.bAllowSpectators)
    {
        return false;
    }
    
    return Super::CanSpectate_Implementation(Viewer, ViewTarget);
}

// GameModeBase에는 HandleMatch 함수들이 없으므로 제거하고 커스텀 함수들로 대체

void AAdvancedGameMode::SetGameState(EGameState NewGameState)
{
    if (CurrentGameState == NewGameState)
    {
        return;
    }
    
    // 상태 전환 검증
    if (!ValidateGameStateTransition(CurrentGameState, NewGameState))
    {
        UE_LOG(LogTemp, Warning, TEXT("GameMode: 유효하지 않은 게임 상태 전환 시도: %s -> %s"),
               *UEnum::GetValueAsString(CurrentGameState),
               *UEnum::GetValueAsString(NewGameState));
        return;
    }
    
    PreviousGameState = CurrentGameState;
    CurrentGameState = NewGameState;
    
    // 상태별 특수 처리
    switch (NewGameState)
    {
        case EGameState::InProgress:
            if (PreviousGameState == EGameState::WaitingToStart)
            {
                GameStartTime = GetWorld()->GetTimeSeconds();
            }
            else if (PreviousGameState == EGameState::Paused)
            {
                TotalPauseTime += GetWorld()->GetTimeSeconds() - PauseStartTime;
            }
            break;
            
        case EGameState::Paused:
            PauseStartTime = GetWorld()->GetTimeSeconds();
            break;
            
        case EGameState::GameOver:
        case EGameState::Victory:
        case EGameState::Defeat:
            GameEndTime = GetWorld()->GetTimeSeconds();
            break;
    }
    
    // 델리게이트 브로드캐스트
    OnGameStateChanged.Broadcast(CurrentGameState);
    
    UE_LOG(LogTemp, Log, TEXT("GameMode: 게임 상태 변경됨 - %s -> %s"),
           *UEnum::GetValueAsString(PreviousGameState),
           *UEnum::GetValueAsString(CurrentGameState));
}

void AAdvancedGameMode::StartGame()
{
    if (CurrentGameState != EGameState::WaitingToStart)
    {
        UE_LOG(LogTemp, Warning, TEXT("GameMode: 시작할 수 없는 상태입니다 - %s"),
               *UEnum::GetValueAsString(CurrentGameState));
        return;
    }
    
    SetGameState(EGameState::InProgress);
    UE_LOG(LogTemp, Log, TEXT("GameMode: 게임이 시작되었습니다!"));
}

void AAdvancedGameMode::EndGame(bool bVictory)
{
    if (CurrentGameState != EGameState::InProgress)
    {
        return;
    }
    
    SetGameState(bVictory ? EGameState::Victory : EGameState::Defeat);
    UE_LOG(LogTemp, Log, TEXT("GameMode: 게임이 종료되었습니다! 결과: %s"),
           bVictory ? TEXT("승리") : TEXT("패배"));
}

void AAdvancedGameMode::PauseGame()
{
    if (CurrentGameState == EGameState::InProgress)
    {
        SetGameState(EGameState::Paused);
        UE_LOG(LogTemp, Log, TEXT("GameMode: 게임이 일시정지되었습니다."));
    }
}

void AAdvancedGameMode::ResumeGame()
{
    if (CurrentGameState == EGameState::Paused)
    {
        SetGameState(EGameState::InProgress);
        UE_LOG(LogTemp, Log, TEXT("GameMode: 게임이 재개되었습니다."));
    }
}

void AAdvancedGameMode::RestartGame()
{
    // 모든 플레이어 통계 리셋
    for (auto& StatsPair : PlayerStatistics)
    {
        StatsPair.Value = FPlayerStats();
    }
    
    // 시간 관련 변수 리셋
    GameStartTime = 0.0f;
    GameEndTime = 0.0f;
    TotalPauseTime = 0.0f;
    PauseStartTime = 0.0f;
    
    // 게임 상태 리셋
    SetGameState(EGameState::WaitingToStart);
    
    UE_LOG(LogTemp, Log, TEXT("GameMode: 게임이 재시작되었습니다."));
}

int32 AAdvancedGameMode::GetPlayerCount() const
{
    return ConnectedPlayers.Num();
}

TArray<APlayerController*> AAdvancedGameMode::GetAllPlayerControllers() const
{
    return ConnectedPlayers;
}

void AAdvancedGameMode::KickPlayer(APlayerController* PlayerToKick, const FString& Reason)
{
    if (!PlayerToKick || !ConnectedPlayers.Contains(PlayerToKick))
    {
        return;
    }
    
    UE_LOG(LogTemp, Log, TEXT("GameMode: 플레이어 추방됨 - %s, 사유: %s"),
           *PlayerToKick->GetName(), *Reason);
    
    // 플레이어 연결 해제
    PlayerToKick->ClientReturnToMainMenuWithTextReason(FText::FromString(Reason));
}

void AAdvancedGameMode::AddScore(APlayerController* PlayerController, int32 Points)
{
    if (!PlayerController || Points <= 0)
    {
        return;
    }
    
    FPlayerStats* Stats = PlayerStatistics.Find(PlayerController);
    if (Stats)
    {
        Stats->Score += Points;
        
        if (bDebugMode)
        {
            UE_LOG(LogTemp, Log, TEXT("GameMode: %s 점수 +%d (총 %d점)"),
                   *PlayerController->GetName(), Points, Stats->Score);
        }
    }
}

void AAdvancedGameMode::AddKill(APlayerController* PlayerController)
{
    if (!PlayerController)
    {
        return;
    }
    
    FPlayerStats* Stats = PlayerStatistics.Find(PlayerController);
    if (Stats)
    {
        Stats->Kills++;
        
        if (bDebugMode)
        {
            UE_LOG(LogTemp, Log, TEXT("GameMode: %s 킬 +1 (총 %d킬)"),
                   *PlayerController->GetName(), Stats->Kills);
        }
    }
}

void AAdvancedGameMode::AddDeath(APlayerController* PlayerController)
{
    if (!PlayerController)
    {
        return;
    }
    
    FPlayerStats* Stats = PlayerStatistics.Find(PlayerController);
    if (Stats)
    {
        Stats->Deaths++;
        
        if (bDebugMode)
        {
            UE_LOG(LogTemp, Log, TEXT("GameMode: %s 데스 +1 (총 %d데스)"),
                   *PlayerController->GetName(), Stats->Deaths);
        }
    }
}

FPlayerStats AAdvancedGameMode::GetPlayerStats(APlayerController* PlayerController) const
{
    if (const FPlayerStats* Stats = PlayerStatistics.Find(PlayerController))
    {
        return *Stats;
    }
    return FPlayerStats();
}

void AAdvancedGameMode::UpdateGameSettings(const FGameSettings& NewSettings)
{
    GameSettings = NewSettings;
    UE_LOG(LogTemp, Log, TEXT("GameMode: 게임 설정이 업데이트되었습니다."));
}

float AAdvancedGameMode::GetRemainingGameTime() const
{
    if (CurrentGameState != EGameState::InProgress || GameSettings.GameTimeLimit <= 0.0f)
    {
        return -1.0f; // 무제한 시간
    }
    
    const float ElapsedTime = GetElapsedGameTime();
    return FMath::Max(0.0f, GameSettings.GameTimeLimit - ElapsedTime);
}

float AAdvancedGameMode::GetElapsedGameTime() const
{
    if (GameStartTime <= 0.0f)
    {
        return 0.0f;
    }
    
    float ElapsedTime;
    
    if (CurrentGameState == EGameState::Paused)
    {
        ElapsedTime = PauseStartTime - GameStartTime - TotalPauseTime;
    }
    else
    {
        ElapsedTime = GetWorld()->GetTimeSeconds() - GameStartTime - TotalPauseTime;
    }
    
    return FMath::Max(0.0f, ElapsedTime);
}

void AAdvancedGameMode::AddGameTime(float AdditionalTime)
{
    GameSettings.GameTimeLimit += AdditionalTime;
    UE_LOG(LogTemp, Log, TEXT("GameMode: 게임 시간 연장됨 +%.1f초 (총 %.1f초)"),
           AdditionalTime, GameSettings.GameTimeLimit);
}

void AAdvancedGameMode::PrintGameModeStatus() const
{
    UE_LOG(LogTemp, Log, TEXT("=== GameMode 상태 정보 ==="));
    UE_LOG(LogTemp, Log, TEXT("게임 상태: %s"), *UEnum::GetValueAsString(CurrentGameState));
    UE_LOG(LogTemp, Log, TEXT("연결된 플레이어: %d / %d"), GetPlayerCount(), GameSettings.MaxPlayers);
    UE_LOG(LogTemp, Log, TEXT("난이도: %s"), *UEnum::GetValueAsString(GameSettings.Difficulty));
    UE_LOG(LogTemp, Log, TEXT("게임 시간: %.1f / %.1f초"), GetElapsedGameTime(), GameSettings.GameTimeLimit);
    UE_LOG(LogTemp, Log, TEXT("관전자 허용: %s"), GameSettings.bAllowSpectators ? TEXT("예") : TEXT("아니오"));
    UE_LOG(LogTemp, Log, TEXT("치트 허용: %s"), GameSettings.bAllowCheats ? TEXT("예") : TEXT("아니오"));
    UE_LOG(LogTemp, Log, TEXT("========================"));
}

void AAdvancedGameMode::EnableCheats(bool bEnable)
{
    GameSettings.bAllowCheats = bEnable;
    UE_LOG(LogTemp, Log, TEXT("GameMode: 치트 %s"), bEnable ? TEXT("활성화됨") : TEXT("비활성화됨"));
}

bool AAdvancedGameMode::ExecuteCheat(const FString& CheatCommand, APlayerController* PlayerController)
{
    if (!GameSettings.bAllowCheats)
    {
        UE_LOG(LogTemp, Warning, TEXT("GameMode: 치트가 비활성화되어 있습니다."));
        return false;
    }
    
    return ProcessCheatCommand(CheatCommand, PlayerController);
}

void AAdvancedGameMode::UpdateGameLogic(float DeltaTime)
{
    // 게임 시간 제한 체크
    if (GameSettings.GameTimeLimit > 0.0f && GetRemainingGameTime() <= 0.0f)
    {
        HandleGameTimeLimit();
    }
}

void AAdvancedGameMode::UpdatePlayerStatistics()
{
    // 각 플레이어의 플레이 시간 업데이트
    const float CurrentTime = GetWorld()->GetTimeSeconds();
    
    for (auto& StatsPair : PlayerStatistics)
    {
        APlayerController* PlayerController = StatsPair.Key;
        FPlayerStats& Stats = StatsPair.Value;
        
        if (IsValid(PlayerController) && CurrentGameState == EGameState::InProgress)
        {
            Stats.PlayTime += 1.0f; // 1초 추가
        }
    }
}

void AAdvancedGameMode::HandleGameTimeLimit()
{
    UE_LOG(LogTemp, Log, TEXT("GameMode: 게임 시간 종료!"));
    EndGame(false); // 시간 종료는 일반적으로 패배로 처리
}

void AAdvancedGameMode::BroadcastTimeUpdate()
{
    if (CurrentGameState == EGameState::InProgress)
    {
        const float RemainingTime = GetRemainingGameTime();
        OnGameTimeUpdate.Broadcast(RemainingTime);
    }
}

int32 AAdvancedGameMode::GetNextAvailablePlayerIndex() const
{
    // 단순히 현재 플레이어 수를 반환 (0부터 시작)
    return ConnectedPlayers.Num() - 1;
}

void AAdvancedGameMode::InitializePlayerStats(APlayerController* PlayerController)
{
    if (!PlayerController)
    {
        return;
    }
    
    PlayerStatistics.Add(PlayerController, FPlayerStats());
}

void AAdvancedGameMode::CleanupPlayerData(APlayerController* PlayerController)
{
    if (!PlayerController)
    {
        return;
    }
    
    PlayerStatistics.Remove(PlayerController);
}

bool AAdvancedGameMode::ProcessCheatCommand(const FString& Command, APlayerController* PlayerController)
{
    // 기본적인 치트 명령어들 처리
    if (Command.StartsWith(TEXT("god")))
    {
        // 무적 모드 (실제 구현은 PlayerController나 Pawn에서)
        UE_LOG(LogTemp, Log, TEXT("Cheat: God Mode 토글됨 - %s"), *PlayerController->GetName());
        return true;
    }
    else if (Command.StartsWith(TEXT("fly")))
    {
        // 비행 모드
        UE_LOG(LogTemp, Log, TEXT("Cheat: Fly Mode 토글됨 - %s"), *PlayerController->GetName());
        return true;
    }
    else if (Command.StartsWith(TEXT("score")))
    {
        // 점수 추가
        FString ScoreString = Command.RightChop(6); // "score " 제거
        int32 ScoreToAdd = FCString::Atoi(*ScoreString);
        AddScore(PlayerController, ScoreToAdd);
        return true;
    }
    else if (Command.Equals(TEXT("restart")))
    {
        // 게임 재시작
        RestartGame();
        return true;
    }
    
    UE_LOG(LogTemp, Warning, TEXT("GameMode: 알 수 없는 치트 명령어 - %s"), *Command);
    return false;
}

bool AAdvancedGameMode::ValidateGameStateTransition(EGameState FromState, EGameState ToState) const
{
    // 유효한 상태 전환인지 확인
    switch (FromState)
    {
        case EGameState::WaitingToStart:
            return ToState == EGameState::InProgress;
            
        case EGameState::InProgress:
            return ToState == EGameState::Paused || 
                   ToState == EGameState::GameOver ||
                   ToState == EGameState::Victory ||
                   ToState == EGameState::Defeat;
                   
        case EGameState::Paused:
            return ToState == EGameState::InProgress ||
                   ToState == EGameState::GameOver;
                   
        case EGameState::GameOver:
        case EGameState::Victory:
        case EGameState::Defeat:
            return ToState == EGameState::WaitingToStart; // 재시작만 가능
            
        default:
            return false;
    }
}

void AAdvancedGameMode::MonitorPerformance() const
{
    // 기본적인 성능 정보 출력 (디버그 모드에서만)
    if (GEngine)
    {
        const float FrameTime = GetWorld()->GetDeltaSeconds();
        const float FPS = 1.0f / FrameTime;
        
        // 매우 낮은 FPS일 때만 경고 출력
        if (FPS < 30.0f)
        {
            UE_LOG(LogTemp, Warning, TEXT("성능 경고: FPS %.1f (프레임 시간: %.3fms)"), 
                   FPS, FrameTime * 1000.0f);
        }
    }
}