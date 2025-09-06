#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "AdvancedPlayerController.generated.h"

class UUserWidget;
class APawn;
class UCameraShakeBase;

/**
 * 입력 모드를 정의하는 열거형
 */
UENUM(BlueprintType)
enum class EInputMode : uint8
{
    GameOnly        UMETA(DisplayName = "게임만"),
    UIOnly          UMETA(DisplayName = "UI만"),
    GameAndUI       UMETA(DisplayName = "게임과 UI")
};

/**
 * 플레이어 설정을 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FPlayerSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player Settings")
    float MouseSensitivity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player Settings")
    bool bInvertYAxis;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player Settings")
    float MasterVolume;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player Settings")
    int32 GraphicsQuality;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player Settings")
    bool bEnableVSync;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player Settings")
    FString PlayerName;

    FPlayerSettings()
    {
        MouseSensitivity = 1.0f;
        bInvertYAxis = false;
        MasterVolume = 1.0f;
        GraphicsQuality = 3; // 고품질
        bEnableVSync = true;
        PlayerName = TEXT("Player");
    }
};

/**
 * 네트워크 상태 정보를 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FNetworkInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Network")
    float Ping;

    UPROPERTY(BlueprintReadOnly, Category = "Network")
    float PacketLoss;

    UPROPERTY(BlueprintReadOnly, Category = "Network")
    bool bIsConnected;

    UPROPERTY(BlueprintReadOnly, Category = "Network")
    FString ServerName;

    FNetworkInfo()
    {
        Ping = 0.0f;
        PacketLoss = 0.0f;
        bIsConnected = false;
        ServerName = TEXT("");
    }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInputModeChanged, EInputMode, NewInputMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerSettingsChanged, const FPlayerSettings&, NewSettings, const FPlayerSettings&, OldSettings);

/**
 * 플레이어 컨트롤러
 * 복잡한 입력 관리와 플레이어 상태를 처리하는 플레이어 컨트롤러
 */
UCLASS()
class PORTFOLIO_API AAdvancedPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    AAdvancedPlayerController();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
    virtual void Tick(float DeltaTime) override;
    virtual void SetupInputComponent() override;
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

    // 입력 모드 관리
    UFUNCTION(BlueprintCallable, Category = "Input Management")
    void SetCustomInputMode(EInputMode NewInputMode);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Input Management")
    EInputMode GetCurrentInputMode() const { return CurrentInputMode; }

    // UI 관리
    UFUNCTION(BlueprintCallable, Category = "UI Management")
    void ShowWidget(TSubclassOf<UUserWidget> WidgetClass, bool bAddToViewport = true);

    UFUNCTION(BlueprintCallable, Category = "UI Management")
    void HideWidget(TSubclassOf<UUserWidget> WidgetClass);

    UFUNCTION(BlueprintCallable, Category = "UI Management")
    void HideAllWidgets();

    UFUNCTION(BlueprintCallable, Category = "UI Management")
    UUserWidget* GetWidget(TSubclassOf<UUserWidget> WidgetClass) const;

    // 플레이어 설정
    UFUNCTION(BlueprintCallable, Category = "Player Settings")
    void UpdatePlayerSettings(const FPlayerSettings& NewSettings);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Player Settings")
    FPlayerSettings GetPlayerSettings() const { return PlayerSettings; }

    UFUNCTION(BlueprintCallable, Category = "Player Settings")
    void SavePlayerSettings();

    UFUNCTION(BlueprintCallable, Category = "Player Settings")
    void LoadPlayerSettings();

    // 네트워크 정보
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Network")
    FNetworkInfo GetNetworkInfo() const;

    UFUNCTION(BlueprintCallable, Category = "Network")
    void UpdateNetworkInfo();

    // 스펙테이터 모드
    UFUNCTION(BlueprintCallable, Category = "Spectator")
    void EnableSpectatorMode();

    UFUNCTION(BlueprintCallable, Category = "Spectator")
    void DisableSpectatorMode();

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Spectator")
    bool IsInSpectatorMode() const;

    // 치트 시스템
    UFUNCTION(BlueprintCallable, Category = "Cheats")
    void ExecuteConsoleCommand(const FString& Command);

    UFUNCTION(BlueprintCallable, Category = "Cheats")
    void ToggleDebugCamera();

    // 카메라 제어
    UFUNCTION(BlueprintCallable, Category = "Camera")
    void SetCameraShake(TSubclassOf<class UCameraShakeBase> ShakeClass, float Scale = 1.0f);

    UFUNCTION(BlueprintCallable, Category = "Camera")
    void SetCameraFade(bool bShouldFadeOut, FLinearColor FadeColor = FLinearColor::Black, float FadeTime = 1.0f);

    // 입력 처리 함수들
    UFUNCTION(BlueprintCallable, Category = "Input")
    void PauseGame();

    UFUNCTION(BlueprintCallable, Category = "Input")
    void OpenMainMenu();

    UFUNCTION(BlueprintCallable, Category = "Input")
    void ToggleInventory();

    UFUNCTION(BlueprintCallable, Category = "Input")
    void QuickSave();

    UFUNCTION(BlueprintCallable, Category = "Input")
    void QuickLoad();

    // 디버그 기능
    UFUNCTION(BlueprintCallable, Category = "Debug")
    void SetDebugMode(bool bNewDebugMode) { bDebugMode = bNewDebugMode; }

    UFUNCTION(BlueprintCallable, Category = "Debug")
    void PrintPlayerStatus() const;

    UFUNCTION(BlueprintCallable, Category = "Debug")
    void ShowDebugInfo(bool bShow);

    // 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "Input Events")
    FOnInputModeChanged OnInputModeChanged;

    UPROPERTY(BlueprintAssignable, Category = "Player Events")
    FOnPlayerSettingsChanged OnPlayerSettingsChanged;

protected:
    // 현재 입력 모드
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Input Management")
    EInputMode CurrentInputMode;

    // 플레이어 설정
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player Settings")
    FPlayerSettings PlayerSettings;

    // UI 위젯 관리
    UPROPERTY()
    TMap<TSubclassOf<UUserWidget>, UUserWidget*> ActiveWidgets;

    // 메인 메뉴 위젯 클래스
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Classes")
    TSubclassOf<UUserWidget> MainMenuWidgetClass;

    // 인벤토리 위젯 클래스
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Classes")
    TSubclassOf<UUserWidget> InventoryWidgetClass;

    // 일시정지 위젯 클래스
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI Classes")
    TSubclassOf<UUserWidget> PauseMenuWidgetClass;

    // 네트워크 정보
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
    FNetworkInfo NetworkInfo;

    // 디버그 모드
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug")
    bool bDebugMode;

    // 스펙테이터 모드 관련
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Spectator")
    bool bIsSpectating;

    UPROPERTY()
    APawn* PreviousPawn; // 스펙테이터 모드 전의 폰 저장

private:
    // 타이머 핸들들
    FTimerHandle NetworkUpdateTimerHandle;
    FTimerHandle DebugInfoTimerHandle;

    // 입력 바인딩 함수들
    void BindInputActions();
    void UnbindInputActions();

    // 입력 콜백 함수들
    UFUNCTION()
    void OnPausePressed();

    UFUNCTION()
    void OnMainMenuPressed();

    UFUNCTION()
    void OnInventoryPressed();

    UFUNCTION()
    void OnQuickSavePressed();

    UFUNCTION()
    void OnQuickLoadPressed();

    UFUNCTION()
    void OnDebugCameraPressed();

    // UI 관리 헬퍼 함수들
    void UpdateInputModeForUI();
    UUserWidget* CreateWidgetInstance(TSubclassOf<UUserWidget> WidgetClass);

    // 설정 관리
    void ApplyPlayerSettings();
    FString GetPlayerSettingsFilePath() const;

    // 네트워크 관련
    void UpdatePingAndPacketLoss();
    
    // 디버그 정보 표시
    void DisplayDebugInfo() const;
    void UpdateDebugInfoDisplay();

    // 카메라 관리
    void ResetCameraSettings();

    // 게임 저장/로드
    bool SaveGameState();
    bool LoadGameState();
};