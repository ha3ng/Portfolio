#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/Engine.h"
#include "StateMachineComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStateChanged, FString, FromState, FString, ToState);

/**
 * 상태머신의 기본 상태 클래스
 * 각 상태는 이 클래스를 상속받아 구현해야 함
 */
UCLASS(BlueprintType, Blueprintable)
class PORTFOLIO_API UBaseState : public UObject
{
    GENERATED_BODY()

public:
    UBaseState();

    // 상태 진입 시 호출
    UFUNCTION(BlueprintImplementableEvent, Category = "State Machine")
    void OnEnterState();

    // 상태 업데이트 (매 틱마다 호출)
    UFUNCTION(BlueprintImplementableEvent, Category = "State Machine")
    void OnUpdateState(float DeltaTime);

    // 상태 종료 시 호출
    UFUNCTION(BlueprintImplementableEvent, Category = "State Machine")
    void OnExitState();

    // 상태 전환 조건 확인
    UFUNCTION(BlueprintImplementableEvent, Category = "State Machine")
    FString CheckTransitions();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "State Machine")
    FString StateName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "State Machine")
    TArray<FString> ValidTransitions;

public:
    // C++ 구현을 위한 가상 함수들 (StateMachineComponent에서 접근할 수 있도록 public으로 변경)
    virtual void EnterState_Implementation() {}
    virtual void UpdateState_Implementation(float DeltaTime) {}
    virtual void ExitState_Implementation() {}
    virtual FString CheckTransitions_Implementation() { return TEXT(""); }
};

/**
 * 상태머신 컴포넌트
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PORTFOLIO_API UStateMachineComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UStateMachineComponent();

protected:
    virtual void BeginPlay() override;

public:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // 상태 등록 (런타임에 동적 추가 가능)
    UFUNCTION(BlueprintCallable, Category = "State Machine")
    void RegisterState(const FString& StateName, UBaseState* StateObject);

    // 상태 전환
    UFUNCTION(BlueprintCallable, Category = "State Machine")
    bool TransitionToState(const FString& NewStateName, bool bForceTransition = false);

    // 현재 상태 반환
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "State Machine")
    FString GetCurrentStateName() const { return CurrentStateName; }

    // 상태 존재 여부 확인
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "State Machine")
    bool HasState(const FString& StateName) const;

    // 상태머신 활성화/비활성화
    UFUNCTION(BlueprintCallable, Category = "State Machine")
    void SetStateMachineActive(bool bNewActive) { bIsStateMachineActive = bNewActive; }

    // 디버그 정보 출력
    UFUNCTION(BlueprintCallable, Category = "State Machine")
    void PrintDebugInfo() const;

    // 델리게이트
    UPROPERTY(BlueprintAssignable, Category = "State Machine")
    FOnStateChanged OnStateChanged;

protected:
    // 현재 상태 정보
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "State Machine")
    FString CurrentStateName;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "State Machine")
    UBaseState* CurrentState;

    // 등록된 상태들 (해시맵으로 빠른 접근)
    UPROPERTY()
    TMap<FString, UBaseState*> StateMap;

    // 상태머신 활성화 여부
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "State Machine")
    bool bIsStateMachineActive;

    // 디버그 모드 (에디터에서만 사용)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug", meta = (CallInEditor = "true"))
    bool bDebugMode;

    // 초기 상태 설정
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "State Machine")
    FString InitialStateName;

private:
    // 성능 최적화를 위한 캐싱
    float LastTransitionTime;
    static constexpr float MIN_TRANSITION_INTERVAL = 0.016f; // 약 60fps
    
    // 메모리 누수 방지를 위한 상태 정리
    void CleanupStates();
    
    // 상태 전환 검증
    bool ValidateTransition(const FString& FromState, const FString& ToState) const;
};