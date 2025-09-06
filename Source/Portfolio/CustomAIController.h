#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "CustomAIController.generated.h"

class UBehaviorTree;
class UBlackboardComponent;
class UAISenseConfig_Sight;
class UAISenseConfig_Hearing;
class APawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTargetPerceptionUpdated, APawn*, PerceivedPawn, bool, bIsHostile);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAIStateChanged, FString, NewState);

/**
 * AI 상태를 정의하는 열거형
 */
UENUM(BlueprintType)
enum class EAIState : uint8
{
    Idle            UMETA(DisplayName = "대기"),
    Patrol          UMETA(DisplayName = "순찰"),
    Investigate     UMETA(DisplayName = "조사"),
    Chase           UMETA(DisplayName = "추격"),
    Attack          UMETA(DisplayName = "공격"),
    Search          UMETA(DisplayName = "탐색"),
    Return          UMETA(DisplayName = "복귀"),
    Stunned         UMETA(DisplayName = "기절")
};

/**
 * AI 행동 설정을 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FAIBehaviorSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Behavior")
    float SightRange;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Behavior")
    float HearingRange;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Behavior")
    float PatrolRadius;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Behavior")
    float InvestigationTime;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Behavior")
    float SearchTime;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Behavior")
    bool bCanHearFootsteps;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Behavior")
    bool bCanSeeInDark;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Behavior")
    TArray<FVector> PatrolPoints;

    FAIBehaviorSettings()
    {
        SightRange = 1000.0f;
        HearingRange = 800.0f;
        PatrolRadius = 500.0f;
        InvestigationTime = 5.0f;
        SearchTime = 10.0f;
        bCanHearFootsteps = true;
        bCanSeeInDark = false;
    }
};

/**
 * AI 컨트롤러
 * AI 행동과 지각 시스템을 관리
 */
UCLASS()
class PORTFOLIO_API ACustomAIController : public AAIController
{
    GENERATED_BODY()

public:
    ACustomAIController();

protected:
    virtual void BeginPlay() override;
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

public:
    virtual void Tick(float DeltaTime) override;

    // AI 상태 관리
    UFUNCTION(BlueprintCallable, Category = "AI State")
    void SetAIState(EAIState NewState);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI State")
    EAIState GetAIState() const { return CurrentAIState; }

    // 행동트리 제어
    UFUNCTION(BlueprintCallable, Category = "AI Behavior")
    void StartBehaviorTree(UBehaviorTree* NewBehaviorTree);

    UFUNCTION(BlueprintCallable, Category = "AI Behavior")
    void StopBehaviorTree();

    // 타겟 관리
    UFUNCTION(BlueprintCallable, Category = "AI Target")
    void SetTarget(APawn* NewTarget);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI Target")
    APawn* GetTarget() const;

    UFUNCTION(BlueprintCallable, Category = "AI Target")
    void ClearTarget();

    // 순찰 지점 관리
    UFUNCTION(BlueprintCallable, Category = "AI Patrol")
    void SetPatrolPoints(const TArray<FVector>& NewPatrolPoints);

    UFUNCTION(BlueprintCallable, Category = "AI Patrol")
    void AddPatrolPoint(const FVector& NewPoint);

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI Patrol")
    FVector GetNextPatrolPoint();

    // 조사 위치 설정
    UFUNCTION(BlueprintCallable, Category = "AI Investigation")
    void SetInvestigationLocation(const FVector& Location);

    // AI 행동 설정
    UFUNCTION(BlueprintCallable, Category = "AI Behavior")
    void UpdateBehaviorSettings(const FAIBehaviorSettings& NewSettings);

    // 디버그 기능
    UFUNCTION(BlueprintCallable, Category = "AI Debug")
    void SetDebugMode(bool bNewDebugMode) { bDebugMode = bNewDebugMode; }

    UFUNCTION(BlueprintCallable, Category = "AI Debug")
    void PrintAIStatus() const;

    // 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "AI Events")
    FOnTargetPerceptionUpdated OnTargetPerceptionUpdated;

    UPROPERTY(BlueprintAssignable, Category = "AI Events")
    FOnAIStateChanged OnAIStateChanged;

protected:
    // 핵심 컴포넌트들
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI Components")
    class UBehaviorTreeComponent* BehaviorTreeComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI Components")
    class UAIPerceptionComponent* AIPerceptionComponent;

    // AI 설정
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Settings")
    UBehaviorTree* DefaultBehaviorTree;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Settings")
    UBlackboardData* DefaultBlackboard;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Settings")
    FAIBehaviorSettings BehaviorSettings;

    // 디버그 모드
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI Debug")
    bool bDebugMode;

    // 현재 AI 상태
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI State")
    EAIState CurrentAIState;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI State")
    EAIState PreviousAIState;

    // 순찰 관련
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI Patrol")
    int32 CurrentPatrolIndex;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI Patrol")
    FVector HomeLocation;

    // 타겟 추적 관련
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI Target")
    APawn* LastKnownTarget;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI Target")
    FVector LastKnownTargetLocation;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI Target")
    float LastTargetSightTime;

    // 지각 설정
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI Perception")
    class UAISenseConfig_Sight* SightConfig;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI Perception")
    class UAISenseConfig_Hearing* HearingConfig;

private:
    // 타이머 핸들들
    FTimerHandle InvestigationTimerHandle;
    FTimerHandle SearchTimerHandle;
    FTimerHandle StateUpdateTimerHandle;

    // 지각 콜백 함수들
    UFUNCTION()
    void OnPerceptionUpdated(const TArray<AActor*>& UpdatedActors);

    UFUNCTION()
    void OnTargetPerceptionInfoUpdated(const FActorPerceptionUpdateInfo& UpdateInfo);

    // AI 상태 업데이트 로직
    void UpdateAILogic(float DeltaTime);

    // 상태별 처리 함수들
    void HandleIdleState();
    void HandlePatrolState();
    void HandleInvestigateState();
    void HandleChaseState();
    void HandleAttackState();
    void HandleSearchState();
    void HandleReturnState();

    // 지각 처리 함수들
    void ProcessSightStimulus(AActor* Actor, const FAIStimulus& Stimulus);
    void ProcessHearingStimulus(AActor* Actor, const FAIStimulus& Stimulus);

    // 블랙보드 업데이트
    void UpdateBlackboardValues();

    // 디버그 드로잉
    void DrawAIDebugInfo() const;

    // 유틸리티 함수들
    bool IsTargetInSight() const;
    bool IsTargetInRange(float Range) const;
    float GetDistanceToTarget() const;
    FVector GetRandomPatrolLocation() const;

    // 상태 전환 조건 체크
    bool ShouldTransitionToChase() const;
    bool ShouldTransitionToAttack() const;
    bool ShouldTransitionToInvestigate() const;
    bool ShouldTransitionToSearch() const;
    bool ShouldTransitionToReturn() const;
};