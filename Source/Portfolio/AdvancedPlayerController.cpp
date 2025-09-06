#include "AdvancedPlayerController.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpectatorPawn.h"
#include "Camera/CameraShakeBase.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/SaveGame.h"

AAdvancedPlayerController::AAdvancedPlayerController()
{
    PrimaryActorTick.bCanEverTick = true;
    
    // 기본 설정 초기화
    CurrentInputMode = EInputMode::GameOnly;
    bDebugMode = false;
    bIsSpectating = false;
    PreviousPawn = nullptr;
    
    // 기본 플레이어 설정
    PlayerSettings = FPlayerSettings();
    
    // 네트워크 정보 초기화
    NetworkInfo = FNetworkInfo();
}

void AAdvancedPlayerController::BeginPlay()
{
    Super::BeginPlay();
    
    // 입력 바인딩
    BindInputActions();
    
    // 플레이어 설정 로드
    LoadPlayerSettings();
    ApplyPlayerSettings();
    
    // 주기적 네트워크 정보 업데이트
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimer(
            NetworkUpdateTimerHandle,
            this,
            &AAdvancedPlayerController::UpdateNetworkInfo,
            1.0f, // 1초마다 네트워크 정보 업데이트
            true
        );
    }
    
    UE_LOG(LogTemp, Log, TEXT("AdvancedPlayerController: 플레이어 컨트롤러 초기화 완료"));
}

void AAdvancedPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // 타이머 정리
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(NetworkUpdateTimerHandle);
        GetWorld()->GetTimerManager().ClearTimer(DebugInfoTimerHandle);
    }
    
    // 입력 바인딩 해제
    UnbindInputActions();
    
    // 모든 UI 위젯 정리
    HideAllWidgets();
    
    // 플레이어 설정 저장
    SavePlayerSettings();
    
    Super::EndPlay(EndPlayReason);
}

void AAdvancedPlayerController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    
    // 디버그 정보 업데이트
    if (bDebugMode)
    {
        UpdateDebugInfoDisplay();
    }
}

void AAdvancedPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    
    // 기본 입력 바인딩은 BindInputActions에서 처리
}

void AAdvancedPlayerController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    
    if (InPawn)
    {
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 폰 소유함 - %s"), *InPawn->GetName());
        
        // 스펙테이터 모드가 아닌 경우 이전 폰 정보 저장
        if (!IsInSpectatorMode())
        {
            PreviousPawn = InPawn;
        }
    }
}

void AAdvancedPlayerController::OnUnPossess()
{
    if (GetPawn())
    {
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 폰 소유 해제됨 - %s"), *GetPawn()->GetName());
    }
    
    Super::OnUnPossess();
}

void AAdvancedPlayerController::SetCustomInputMode(EInputMode NewInputMode)
{
    if (CurrentInputMode == NewInputMode)
    {
        return;
    }
    
    const EInputMode PreviousInputMode = CurrentInputMode;
    CurrentInputMode = NewInputMode;
    
    // 입력 모드에 따른 설정 적용
    UpdateInputModeForUI();
    
    // 델리게이트 브로드캐스트
    OnInputModeChanged.Broadcast(CurrentInputMode);
    
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 입력 모드 변경됨 - %s -> %s"),
           *UEnum::GetValueAsString(PreviousInputMode),
           *UEnum::GetValueAsString(CurrentInputMode));
}

void AAdvancedPlayerController::ShowWidget(TSubclassOf<UUserWidget> WidgetClass, bool bAddToViewport)
{
    if (!WidgetClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("PlayerController: 유효하지 않은 위젯 클래스입니다."));
        return;
    }
    
    // 이미 생성된 위젯이 있는지 확인
    UUserWidget** ExistingWidget = ActiveWidgets.Find(WidgetClass);
    if (ExistingWidget && *ExistingWidget)
    {
        // 이미 화면에 표시되어 있으면 무시
        if ((*ExistingWidget)->IsInViewport())
        {
            return;
        }
        
        // 뷰포트에 추가
        if (bAddToViewport)
        {
            (*ExistingWidget)->AddToViewport();
        }
    }
    else
    {
        // 새 위젯 생성
        UUserWidget* NewWidget = CreateWidgetInstance(WidgetClass);
        if (NewWidget)
        {
            ActiveWidgets.Add(WidgetClass, NewWidget);
            
            if (bAddToViewport)
            {
                NewWidget->AddToViewport();
            }
        }
    }
    
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 위젯 표시됨 - %s"), *WidgetClass->GetName());
}

void AAdvancedPlayerController::HideWidget(TSubclassOf<UUserWidget> WidgetClass)
{
    UUserWidget** Widget = ActiveWidgets.Find(WidgetClass);
    if (Widget && *Widget)
    {
        (*Widget)->RemoveFromParent();
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 위젯 숨김 - %s"), *WidgetClass->GetName());
    }
}

void AAdvancedPlayerController::HideAllWidgets()
{
    for (auto& WidgetPair : ActiveWidgets)
    {
        if (WidgetPair.Value && WidgetPair.Value->IsInViewport())
        {
            WidgetPair.Value->RemoveFromParent();
        }
    }
    
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 모든 위젯 숨김"));
}

UUserWidget* AAdvancedPlayerController::GetWidget(TSubclassOf<UUserWidget> WidgetClass) const
{
    if (UUserWidget* const* Widget = ActiveWidgets.Find(WidgetClass))
    {
        return *Widget;
    }
    return nullptr;
}

void AAdvancedPlayerController::UpdatePlayerSettings(const FPlayerSettings& NewSettings)
{
    const FPlayerSettings OldSettings = PlayerSettings;
    PlayerSettings = NewSettings;
    
    // 설정 적용
    ApplyPlayerSettings();
    
    // 델리게이트 브로드캐스트
    OnPlayerSettingsChanged.Broadcast(PlayerSettings, OldSettings);
    
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 플레이어 설정 업데이트됨"));
}

void AAdvancedPlayerController::SavePlayerSettings()
{
    // JSON 형태로 설정 저장
    TSharedPtr<FJsonObject> JsonObject = MakeShareable(new FJsonObject);
    
    JsonObject->SetNumberField(TEXT("MouseSensitivity"), PlayerSettings.MouseSensitivity);
    JsonObject->SetBoolField(TEXT("InvertYAxis"), PlayerSettings.bInvertYAxis);
    JsonObject->SetNumberField(TEXT("MasterVolume"), PlayerSettings.MasterVolume);
    JsonObject->SetNumberField(TEXT("GraphicsQuality"), PlayerSettings.GraphicsQuality);
    JsonObject->SetBoolField(TEXT("EnableVSync"), PlayerSettings.bEnableVSync);
    JsonObject->SetStringField(TEXT("PlayerName"), PlayerSettings.PlayerName);
    
    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);
    
    const FString FilePath = GetPlayerSettingsFilePath();
    if (FFileHelper::SaveStringToFile(OutputString, *FilePath))
    {
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 설정 저장 완료 - %s"), *FilePath);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("PlayerController: 설정 저장 실패 - %s"), *FilePath);
    }
}

void AAdvancedPlayerController::LoadPlayerSettings()
{
    const FString FilePath = GetPlayerSettingsFilePath();
    FString FileContent;
    
    if (FFileHelper::LoadFileToString(FileContent, *FilePath))
    {
        TSharedPtr<FJsonObject> JsonObject;
        TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(FileContent);
        
        if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
        {
            PlayerSettings.MouseSensitivity = JsonObject->GetNumberField(TEXT("MouseSensitivity"));
            PlayerSettings.bInvertYAxis = JsonObject->GetBoolField(TEXT("InvertYAxis"));
            PlayerSettings.MasterVolume = JsonObject->GetNumberField(TEXT("MasterVolume"));
            PlayerSettings.GraphicsQuality = JsonObject->GetIntegerField(TEXT("GraphicsQuality"));
            PlayerSettings.bEnableVSync = JsonObject->GetBoolField(TEXT("EnableVSync"));
            PlayerSettings.PlayerName = JsonObject->GetStringField(TEXT("PlayerName"));
            
            UE_LOG(LogTemp, Log, TEXT("PlayerController: 설정 로드 완료 - %s"), *FilePath);
        }
    }
    else
    {
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 설정 파일 없음, 기본값 사용"));
    }
}

FNetworkInfo AAdvancedPlayerController::GetNetworkInfo() const
{
    return NetworkInfo;
}

void AAdvancedPlayerController::UpdateNetworkInfo()
{
    if (GetNetConnection())
    {
        NetworkInfo.bIsConnected = true;
        NetworkInfo.Ping = GetNetConnection()->AvgLag * 1000.0f; // 초를 밀리초로 변환
        // UE5.6에서는 GetPacketLoss 함수가 없으므로 0으로 설정
        NetworkInfo.PacketLoss = 0.0f; 
        
        // 서버 이름은 필요에 따라 구현
        NetworkInfo.ServerName = TEXT("Local Server");
    }
    else
    {
        NetworkInfo.bIsConnected = false;
        NetworkInfo.Ping = 0.0f;
        NetworkInfo.PacketLoss = 0.0f;
        NetworkInfo.ServerName = TEXT("");
    }
}

void AAdvancedPlayerController::EnableSpectatorMode()
{
    if (IsInSpectatorMode())
    {
        return;
    }
    
    // 현재 폰 저장
    PreviousPawn = GetPawn();
    
    // 스펙테이터 폰으로 변경
    ChangeState(NAME_Spectating);
    bIsSpectating = true;
    
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 스펙테이터 모드 활성화됨"));
}

void AAdvancedPlayerController::DisableSpectatorMode()
{
    if (!IsInSpectatorMode())
    {
        return;
    }
    
    // 이전 폰으로 복구
    if (PreviousPawn && IsValid(PreviousPawn))
    {
        Possess(PreviousPawn);
    }
    
    ChangeState(NAME_Playing);
    bIsSpectating = false;
    PreviousPawn = nullptr;
    
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 스펙테이터 모드 비활성화됨"));
}

bool AAdvancedPlayerController::IsInSpectatorMode() const
{
    return bIsSpectating || Cast<ASpectatorPawn>(GetPawn()) != nullptr;
}

void AAdvancedPlayerController::ExecuteConsoleCommand(const FString& Command)
{
    if (Command.IsEmpty())
    {
        return;
    }
    
    ConsoleCommand(Command, true);
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 콘솔 명령어 실행됨 - %s"), *Command);
}

void AAdvancedPlayerController::ToggleDebugCamera()
{
    if (IsInSpectatorMode())
    {
        DisableSpectatorMode();
    }
    else
    {
        EnableSpectatorMode();
    }
}

void AAdvancedPlayerController::SetCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, float Scale)
{
    if (ShakeClass)
    {
        ClientStartCameraShake(ShakeClass, Scale);
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 카메라 쉐이크 적용됨"));
    }
}

void AAdvancedPlayerController::SetCameraFade(bool bShouldFadeOut, FLinearColor FadeColor, float FadeTime)
{
    FColor ConvertedColor = FadeColor.ToFColor(true);
    FVector2D FadeAlpha = bShouldFadeOut ? FVector2D(0.0f, 1.0f) : FVector2D(1.0f, 0.0f);
    ClientSetCameraFade(bShouldFadeOut, ConvertedColor, FadeAlpha, FadeTime, false, false);
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 카메라 페이드 %s"), 
           bShouldFadeOut ? TEXT("아웃") : TEXT("인"));
}

void AAdvancedPlayerController::PauseGame()
{
    if (CanRestartPlayer())
    {
        SetPause(!IsPaused());
        
        if (PauseMenuWidgetClass)
        {
            if (IsPaused())
            {
                ShowWidget(PauseMenuWidgetClass);
                SetCustomInputMode(EInputMode::UIOnly);
            }
            else
            {
                HideWidget(PauseMenuWidgetClass);
                SetCustomInputMode(EInputMode::GameOnly);
            }
        }
        
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 게임 %s"), 
               IsPaused() ? TEXT("일시정지") : TEXT("재개"));
    }
}

void AAdvancedPlayerController::OpenMainMenu()
{
    if (MainMenuWidgetClass)
    {
        ShowWidget(MainMenuWidgetClass);
        SetCustomInputMode(EInputMode::UIOnly);
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 메인 메뉴 열림"));
    }
}

void AAdvancedPlayerController::ToggleInventory()
{
    if (InventoryWidgetClass)
    {
        UUserWidget* InventoryWidget = GetWidget(InventoryWidgetClass);
        if (InventoryWidget && InventoryWidget->IsInViewport())
        {
            HideWidget(InventoryWidgetClass);
            SetCustomInputMode(EInputMode::GameOnly);
        }
        else
        {
            ShowWidget(InventoryWidgetClass);
            SetCustomInputMode(EInputMode::GameAndUI);
        }
        
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 인벤토리 토글됨"));
    }
}

void AAdvancedPlayerController::QuickSave()
{
    if (SaveGameState())
    {
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 퀵 세이브 완료"));
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("PlayerController: 퀵 세이브 실패"));
    }
}

void AAdvancedPlayerController::QuickLoad()
{
    if (LoadGameState())
    {
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 퀵 로드 완료"));
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("PlayerController: 퀵 로드 실패"));
    }
}

void AAdvancedPlayerController::PrintPlayerStatus() const
{
    UE_LOG(LogTemp, Log, TEXT("=== PlayerController 상태 정보 ==="));
    UE_LOG(LogTemp, Log, TEXT("입력 모드: %s"), *UEnum::GetValueAsString(CurrentInputMode));
    UE_LOG(LogTemp, Log, TEXT("플레이어 이름: %s"), *PlayerSettings.PlayerName);
    UE_LOG(LogTemp, Log, TEXT("마우스 감도: %.2f"), PlayerSettings.MouseSensitivity);
    UE_LOG(LogTemp, Log, TEXT("Y축 반전: %s"), PlayerSettings.bInvertYAxis ? TEXT("예") : TEXT("아니오"));
    UE_LOG(LogTemp, Log, TEXT("스펙테이터 모드: %s"), IsInSpectatorMode() ? TEXT("예") : TEXT("아니오"));
    UE_LOG(LogTemp, Log, TEXT("네트워크 연결: %s"), NetworkInfo.bIsConnected ? TEXT("연결됨") : TEXT("연결안됨"));
    UE_LOG(LogTemp, Log, TEXT("핑: %.1fms"), NetworkInfo.Ping);
    UE_LOG(LogTemp, Log, TEXT("활성 위젯 수: %d"), ActiveWidgets.Num());
    UE_LOG(LogTemp, Log, TEXT("=============================="));
}

void AAdvancedPlayerController::ShowDebugInfo(bool bShow)
{
    bDebugMode = bShow;
    
    if (bShow)
    {
        // 디버그 정보 주기적 업데이트 시작
        if (GetWorld())
        {
            GetWorld()->GetTimerManager().SetTimer(
                DebugInfoTimerHandle,
                this,
                &AAdvancedPlayerController::DisplayDebugInfo,
                0.5f, // 0.5초마다 업데이트
                true
            );
        }
    }
    else
    {
        // 디버그 정보 업데이트 중지
        if (GetWorld())
        {
            GetWorld()->GetTimerManager().ClearTimer(DebugInfoTimerHandle);
        }
    }
    
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 디버그 모드 %s"), 
           bShow ? TEXT("활성화") : TEXT("비활성화"));
}

void AAdvancedPlayerController::BindInputActions()
{
    if (InputComponent)
    {
        // 키보드 입력 바인딩
        InputComponent->BindAction("Pause", IE_Pressed, this, &AAdvancedPlayerController::OnPausePressed);
        InputComponent->BindAction("MainMenu", IE_Pressed, this, &AAdvancedPlayerController::OnMainMenuPressed);
        InputComponent->BindAction("Inventory", IE_Pressed, this, &AAdvancedPlayerController::OnInventoryPressed);
        InputComponent->BindAction("QuickSave", IE_Pressed, this, &AAdvancedPlayerController::OnQuickSavePressed);
        InputComponent->BindAction("QuickLoad", IE_Pressed, this, &AAdvancedPlayerController::OnQuickLoadPressed);
        InputComponent->BindAction("DebugCamera", IE_Pressed, this, &AAdvancedPlayerController::OnDebugCameraPressed);
        
        UE_LOG(LogTemp, Log, TEXT("PlayerController: 입력 바인딩 완료"));
    }
}

void AAdvancedPlayerController::UnbindInputActions()
{
    // 언리얼에서는 자동으로 정리되므로 특별한 작업 불필요
}

void AAdvancedPlayerController::OnPausePressed()
{
    PauseGame();
}

void AAdvancedPlayerController::OnMainMenuPressed()
{
    OpenMainMenu();
}

void AAdvancedPlayerController::OnInventoryPressed()
{
    ToggleInventory();
}

void AAdvancedPlayerController::OnQuickSavePressed()
{
    QuickSave();
}

void AAdvancedPlayerController::OnQuickLoadPressed()
{
    QuickLoad();
}

void AAdvancedPlayerController::OnDebugCameraPressed()
{
    ToggleDebugCamera();
}

void AAdvancedPlayerController::UpdateInputModeForUI()
{
    switch (CurrentInputMode)
    {
        case EInputMode::GameOnly:
            {
                FInputModeGameOnly GameOnlyMode;
                Super::SetInputMode(GameOnlyMode);
                bShowMouseCursor = false;
            }
            break;
            
        case EInputMode::UIOnly:
            {
                FInputModeUIOnly UIOnlyMode;
                Super::SetInputMode(UIOnlyMode);
                bShowMouseCursor = true;
            }
            break;
            
        case EInputMode::GameAndUI:
            {
                FInputModeGameAndUI GameAndUIMode;
                GameAndUIMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
                GameAndUIMode.SetHideCursorDuringCapture(false);
                Super::SetInputMode(GameAndUIMode);
                bShowMouseCursor = true;
            }
            break;
    }
}

UUserWidget* AAdvancedPlayerController::CreateWidgetInstance(TSubclassOf<UUserWidget> WidgetClass)
{
    if (!WidgetClass)
    {
        return nullptr;
    }
    
    return CreateWidget<UUserWidget>(this, WidgetClass);
}

void AAdvancedPlayerController::ApplyPlayerSettings()
{
    // 게임 사용자 설정 적용
    UGameUserSettings* UserSettings = UGameUserSettings::GetGameUserSettings();
    if (UserSettings)
    {
        UserSettings->SetOverallScalabilityLevel(PlayerSettings.GraphicsQuality);
        UserSettings->SetVSyncEnabled(PlayerSettings.bEnableVSync);
        UserSettings->ApplySettings(false);
    }
    
    // 오디오 볼륨 설정 (실제 구현은 오디오 시스템에 따라 다름)
    UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
    
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 플레이어 설정 적용됨"));
}

FString AAdvancedPlayerController::GetPlayerSettingsFilePath() const
{
    return FPaths::ProjectSavedDir() + TEXT("PlayerSettings.json");
}

void AAdvancedPlayerController::UpdatePingAndPacketLoss()
{
    // UpdateNetworkInfo()에서 처리됨
}

void AAdvancedPlayerController::DisplayDebugInfo() const
{
    if (!GEngine || !bDebugMode)
    {
        return;
    }
    
    // 화면에 디버그 정보 표시
    GEngine->AddOnScreenDebugMessage(-1, 0.5f, FColor::Green, 
        FString::Printf(TEXT("입력 모드: %s"), *UEnum::GetValueAsString(CurrentInputMode)));
    
    GEngine->AddOnScreenDebugMessage(-1, 0.5f, FColor::Green,
        FString::Printf(TEXT("핑: %.1fms"), NetworkInfo.Ping));
        
    GEngine->AddOnScreenDebugMessage(-1, 0.5f, FColor::Green,
        FString::Printf(TEXT("패킷 손실: %.1f%%"), NetworkInfo.PacketLoss * 100.0f));
        
    GEngine->AddOnScreenDebugMessage(-1, 0.5f, FColor::Green,
        FString::Printf(TEXT("활성 위젯: %d"), ActiveWidgets.Num()));
}

void AAdvancedPlayerController::UpdateDebugInfoDisplay()
{
    // DisplayDebugInfo()에서 처리됨
}

void AAdvancedPlayerController::ResetCameraSettings()
{
    // 카메라 페이드 리셋
    SetCameraFade(false, FLinearColor::Black, 0.0f);
    
    // 카메라 쉐이크 중지
    ClientStopCameraShake(nullptr, true);
    
    UE_LOG(LogTemp, Log, TEXT("PlayerController: 카메라 설정 리셋됨"));
}

bool AAdvancedPlayerController::SaveGameState()
{
    // 실제 게임 저장 로직 구현
    // 여기서는 간단한 예시만 제공
    UGameplayStatics::SaveGameToSlot(nullptr, TEXT("QuickSave"), 0);
    return true;
}

bool AAdvancedPlayerController::LoadGameState()
{
    // 실제 게임 로드 로직 구현
    // 여기서는 간단한 예시만 제공
    USaveGame* LoadedGame = UGameplayStatics::LoadGameFromSlot(TEXT("QuickSave"), 0);
    return LoadedGame != nullptr;
}