#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "InteractionSystem.generated.h"

class APlayerController;
class APawn;

/**
 * 인터랙션 타입을 정의하는 열거형
 */
UENUM(BlueprintType)
enum class EInteractionType : uint8
{
    None            UMETA(DisplayName = "None"),
    Activate        UMETA(DisplayName = "활성화"),
    Pickup          UMETA(DisplayName = "줍기"),
    Use             UMETA(DisplayName = "사용"),
    Talk            UMETA(DisplayName = "대화"),
    Examine         UMETA(DisplayName = "조사"),
    Custom          UMETA(DisplayName = "커스텀")
};

/**
 * 인터랙션 데이터를 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FInteractionData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    EInteractionType InteractionType;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    FText InteractionName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    FText InteractionPrompt;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    float InteractionTime;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    bool bRequireLineOfSight;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    bool bCanInteractMultipleTimes;

    FInteractionData()
    {
        InteractionType = EInteractionType::Activate;
        InteractionName = FText::FromString(TEXT("상호작용"));
        InteractionPrompt = FText::FromString(TEXT("E키를 눌러 상호작용"));
        InteractionTime = 0.0f;
        bRequireLineOfSight = true;
        bCanInteractMultipleTimes = true;
    }
};

/**
 * 인터랙션 가능한 오브젝트가 구현해야 하는 인터페이스
 */
UINTERFACE(MinimalAPI, Blueprintable)
class UInteractableObject : public UInterface
{
    GENERATED_BODY()
};

class PORTFOLIO_API IInteractableObject
{
    GENERATED_BODY()

public:
    // 인터랙션 시작 시 호출
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    void OnInteractionStart(APawn* InteractingPawn);

    // 인터랙션 완료 시 호출
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    void OnInteractionComplete(APawn* InteractingPawn);

    // 인터랙션 취소 시 호출
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    void OnInteractionCancel(APawn* InteractingPawn);

    // 플레이어가 인터랙션 범위에 진입했을 때
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    void OnPlayerEnterRange(APawn* PlayerPawn);

    // 플레이어가 인터랙션 범위에서 벗어났을 때
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    void OnPlayerExitRange(APawn* PlayerPawn);

    // 인터랙션 데이터 반환
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    FInteractionData GetInteractionData() const;

    // 인터랙션 가능 여부 확인
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    bool CanInteract(APawn* InteractingPawn) const;

protected:
    // C++ 구현을 위한 가상 함수들
    virtual void InteractionStart_Implementation(APawn* InteractingPawn) {}
    virtual void InteractionComplete_Implementation(APawn* InteractingPawn) {}
    virtual void InteractionCancel_Implementation(APawn* InteractingPawn) {}
    virtual void PlayerEnterRange_Implementation(APawn* PlayerPawn) {}
    virtual void PlayerExitRange_Implementation(APawn* PlayerPawn) {}
    virtual FInteractionData GetInteractionData_Implementation() const { return FInteractionData(); }
    virtual bool CanInteract_Implementation(APawn* InteractingPawn) const { return true; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInteractionStateChanged, AActor*, InteractableActor, bool, bInRange);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnInteractionComplete, APawn*, InteractingPawn, AActor*, InteractableActor, EInteractionType, InteractionType);

/**
 * 인터랙션 시스템 컴포넌트
 * 복잡한 인터랙션 로직을 관리하는 시스템
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PORTFOLIO_API UInteractionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UInteractionComponent();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // 인터랙션 시작
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    bool StartInteraction(AActor* TargetActor = nullptr);

    // 인터랙션 취소
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void CancelInteraction();

    // 인터랙션 범위 내 오브젝트 검색
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    TArray<AActor*> GetInteractableActorsInRange() const;

    // 현재 대상 반환
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Interaction")
    AActor* GetCurrentTarget() const { return CurrentTarget; }

    // 인터랙션 진행 상태 반환
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Interaction")
    bool IsInteracting() const { return bIsInteracting; }

    // 인터랙션 진행도 반환 (0.0 ~ 1.0)
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Interaction")
    float GetInteractionProgress() const;

    // 인터랙션 설정
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void SetInteractionRange(float NewRange);

    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void SetDebugMode(bool bNewDebugMode) { bDebugMode = bNewDebugMode; }

    // 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "Interaction")
    FOnInteractionStateChanged OnInteractionStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "Interaction")
    FOnInteractionComplete OnInteractionComplete;

protected:
    // 인터랙션 감지 구체
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
    class USphereComponent* InteractionSphere;

    // 인터랙션 범위
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "50.0", ClampMax = "1000.0"))
    float InteractionRange;

    // 자동 타겟 선택 여부
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    bool bAutoSelectTarget;

    // 시선 체크 여부
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    bool bRequireLineOfSight;

    // 시선 체크 간격 (성능 최적화)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0.1", ClampMax = "1.0"))
    float LineOfSightCheckInterval;

    // 디버그 모드
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug")
    bool bDebugMode;

    // 현재 상태
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
    AActor* CurrentTarget;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
    bool bIsInteracting;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
    float InteractionStartTime;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
    float RequiredInteractionTime;

    // 범위 내 인터랙션 가능 액터들
    UPROPERTY()
    TArray<AActor*> InteractableActorsInRange;

private:
    // 타이머 핸들
    FTimerHandle LineOfSightTimerHandle;
    FTimerHandle InteractionTimerHandle;

    // 마지막 시선 체크 시간
    float LastLineOfSightCheck;

    // 인터랙션 오버랩 콜백
    UFUNCTION()
    void OnInteractionSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                       UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
                                       const FHitResult& SweepResult);

    UFUNCTION()
    void OnInteractionSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                     UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

    // 가장 가까운 인터랙션 대상 찾기
    AActor* FindBestInteractionTarget() const;

    // 시선 체크
    bool HasLineOfSightToTarget(AActor* Target) const;

    // 인터랙션 완료 처리
    void CompleteInteraction();

    // 주기적 시선 체크
    void PerformLineOfSightCheck();

    // 디버그 드로우
    void DrawInteractionDebug() const;
};