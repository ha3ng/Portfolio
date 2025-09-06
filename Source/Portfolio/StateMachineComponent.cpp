#include "StateMachineComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

UBaseState::UBaseState()
{
    StateName = TEXT("DefaultState");
}

UStateMachineComponent::UStateMachineComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics; // 물리 계산 전에 상태 업데이트
    
    bIsStateMachineActive = true;
    bDebugMode = false;
    CurrentState = nullptr;
    LastTransitionTime = 0.0f;
    InitialStateName = TEXT("");
}

void UStateMachineComponent::BeginPlay()
{
    Super::BeginPlay();
    
    // 초기 상태 설정 (지연 초기화로 안정성 확보)
    if (!InitialStateName.IsEmpty() && HasState(InitialStateName))
    {
        GetWorld()->GetTimerManager().SetTimerForNextTick([this]()
        {
            TransitionToState(InitialStateName, true);
        });
    }
}

void UStateMachineComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!bIsStateMachineActive || !CurrentState)
    {
        return;
    }

    // 현재 상태 업데이트
    CurrentState->UpdateState_Implementation(DeltaTime);

    // 자동 전환 체크 (성능 최적화를 위해 최소 간격 적용)
    const float CurrentTime = GetWorld()->GetTimeSeconds();
    if (CurrentTime - LastTransitionTime >= MIN_TRANSITION_INTERVAL)
    {
        FString NextStateName = CurrentState->CheckTransitions_Implementation();
        if (!NextStateName.IsEmpty() && NextStateName != CurrentStateName)
        {
            TransitionToState(NextStateName);
        }
    }

    // 디버그 정보 출력 (에디터에서만)
    if (bDebugMode && GEngine)
    {
        FString DebugString = FString::Printf(TEXT("현재 상태: %s"), *CurrentStateName);
        GEngine->AddOnScreenDebugMessage(-1, 0.0f, FColor::Yellow, DebugString);
    }
}

void UStateMachineComponent::RegisterState(const FString& StateName, UBaseState* StateObject)
{
    if (!StateObject)
    {
        UE_LOG(LogTemp, Warning, TEXT("StateMachine: null 상태 객체를 등록하려고 시도했습니다: %s"), *StateName);
        return;
    }

    // 기존 상태가 있으면 정리
    if (UBaseState** ExistingState = StateMap.Find(StateName))
    {
        if (*ExistingState && *ExistingState != StateObject)
        {
            (*ExistingState)->ConditionalBeginDestroy();
        }
    }

    StateObject->StateName = StateName;
    StateMap.Add(StateName, StateObject);
    
    UE_LOG(LogTemp, Log, TEXT("StateMachine: 상태 등록됨 - %s"), *StateName);
}

bool UStateMachineComponent::TransitionToState(const FString& NewStateName, bool bForceTransition)
{
    // 상태 존재 확인
    UBaseState** NewStatePtr = StateMap.Find(NewStateName);
    if (!NewStatePtr || !*NewStatePtr)
    {
        UE_LOG(LogTemp, Warning, TEXT("StateMachine: 존재하지 않는 상태로 전환 시도: %s"), *NewStateName);
        return false;
    }

    // 같은 상태로의 전환 방지
    if (CurrentStateName == NewStateName && !bForceTransition)
    {
        return false;
    }

    // 전환 검증 (강제 전환이 아닌 경우)
    if (!bForceTransition && !ValidateTransition(CurrentStateName, NewStateName))
    {
        UE_LOG(LogTemp, Warning, TEXT("StateMachine: 유효하지 않은 상태 전환: %s -> %s"), 
               *CurrentStateName, *NewStateName);
        return false;
    }

    const FString PreviousStateName = CurrentStateName;
    
    // 현재 상태 종료
    if (CurrentState)
    {
        CurrentState->ExitState_Implementation();
    }

    // 새로운 상태로 전환
    CurrentState = *NewStatePtr;
    CurrentStateName = NewStateName;
    LastTransitionTime = GetWorld()->GetTimeSeconds();

    // 새로운 상태 시작
    if (CurrentState)
    {
        CurrentState->EnterState_Implementation();
    }

    // 델리게이트 브로드캐스트
    OnStateChanged.Broadcast(PreviousStateName, CurrentStateName);
    
    UE_LOG(LogTemp, Log, TEXT("StateMachine: 상태 전환 완료 - %s -> %s"), 
           *PreviousStateName, *CurrentStateName);
    
    return true;
}

bool UStateMachineComponent::HasState(const FString& StateName) const
{
    return StateMap.Contains(StateName);
}

void UStateMachineComponent::PrintDebugInfo() const
{
    UE_LOG(LogTemp, Log, TEXT("=== StateMachine 디버그 정보 ==="));
    UE_LOG(LogTemp, Log, TEXT("현재 상태: %s"), *CurrentStateName);
    UE_LOG(LogTemp, Log, TEXT("활성화 여부: %s"), bIsStateMachineActive ? TEXT("True") : TEXT("False"));
    UE_LOG(LogTemp, Log, TEXT("등록된 상태 수: %d"), StateMap.Num());
    
    for (const auto& StatePair : StateMap)
    {
        UE_LOG(LogTemp, Log, TEXT("  - %s"), *StatePair.Key);
    }
    UE_LOG(LogTemp, Log, TEXT("============================"));
}

void UStateMachineComponent::CleanupStates()
{
    for (auto& StatePair : StateMap)
    {
        if (StatePair.Value)
        {
            StatePair.Value->ConditionalBeginDestroy();
        }
    }
    StateMap.Empty();
    CurrentState = nullptr;
    CurrentStateName = TEXT("");
}

bool UStateMachineComponent::ValidateTransition(const FString& FromState, const FString& ToState) const
{
    // 빈 상태에서는 어디로든 전환 가능
    if (FromState.IsEmpty())
    {
        return true;
    }

    UBaseState* const* FromStatePtr = StateMap.Find(FromState);
    if (!FromStatePtr || !*FromStatePtr)
    {
        return false;
    }

    const UBaseState* FromStateObj = *FromStatePtr;
    return FromStateObj->ValidTransitions.IsEmpty() || 
           FromStateObj->ValidTransitions.Contains(ToState);
}