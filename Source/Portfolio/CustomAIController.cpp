#include "CustomAIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AIPerceptionTypes.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISense_Hearing.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"

ACustomAIController::ACustomAIController()
{
    PrimaryActorTick.bCanEverTick = true;
    
    // 행동트리 컴포넌트 생성
    BehaviorTreeComponent = CreateDefaultSubobject<UBehaviorTreeComponent>(TEXT("BehaviorTreeComponent"));
    
    // AI 지각 컴포넌트 생성
    AIPerceptionComponent = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerceptionComponent"));
    SetPerceptionComponent(*AIPerceptionComponent);
    
    // 시각 설정
    SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
    SightConfig->SightRadius = 1000.0f;
    SightConfig->LoseSightRadius = 1200.0f;
    SightConfig->PeripheralVisionAngleDegrees = 90.0f;
    SightConfig->SetMaxAge(5.0f);
    SightConfig->AutoSuccessRangeFromLastSeenLocation = 300.0f;
    SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
    SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
    SightConfig->DetectionByAffiliation.bDetectEnemies = true;
    
    // 청각 설정
    HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("HearingConfig"));
    HearingConfig->HearingRange = 800.0f;
    HearingConfig->SetMaxAge(3.0f);
    HearingConfig->DetectionByAffiliation.bDetectNeutrals = true;
    HearingConfig->DetectionByAffiliation.bDetectFriendlies = true;
    HearingConfig->DetectionByAffiliation.bDetectEnemies = true;
    
    // 지각 컴포넌트에 감각 설정 추가
    AIPerceptionComponent->ConfigureSense(*SightConfig);
    AIPerceptionComponent->ConfigureSense(*HearingConfig);
    AIPerceptionComponent->SetDominantSense(SightConfig->GetSenseImplementation());
    
    // 기본 설정 초기화
    CurrentAIState = EAIState::Idle;
    PreviousAIState = EAIState::Idle;
    CurrentPatrolIndex = 0;
    bDebugMode = false;
    LastKnownTarget = nullptr;
    LastTargetSightTime = 0.0f;
    HomeLocation = FVector::ZeroVector;
    LastKnownTargetLocation = FVector::ZeroVector;
}

void ACustomAIController::BeginPlay()
{
    Super::BeginPlay();
    
    // 홈 위치 설정
    if (GetPawn())
    {
        HomeLocation = GetPawn()->GetActorLocation();
    }
    
    // 지각 이벤트 바인딩
    if (AIPerceptionComponent)
    {
        AIPerceptionComponent->OnPerceptionUpdated.AddDynamic(this, &ACustomAIController::OnPerceptionUpdated);
        AIPerceptionComponent->OnTargetPerceptionInfoUpdated.AddDynamic(this, &ACustomAIController::OnTargetPerceptionInfoUpdated);
    }
    
    // 주기적 AI 로직 업데이트 시작
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimer(
            StateUpdateTimerHandle,
            [this]() { UpdateAILogic(0.1f); },
            0.1f,
            true
        );
    }
}

void ACustomAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    
    // 기본 행동트리 시작
    if (DefaultBehaviorTree)
    {
        StartBehaviorTree(DefaultBehaviorTree);
    }
}

void ACustomAIController::OnUnPossess()
{
    StopBehaviorTree();
    Super::OnUnPossess();
}

void ACustomAIController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    
    // 디버그 정보 표시
    if (bDebugMode)
    {
        DrawAIDebugInfo();
    }
}

void ACustomAIController::SetAIState(EAIState NewState)
{
    if (CurrentAIState == NewState)
    {
        return;
    }
    
    PreviousAIState = CurrentAIState;
    CurrentAIState = NewState;
    
    // 블랙보드 업데이트
    if (UBlackboardComponent* BlackboardComp = const_cast<UBlackboardComponent*>(GetBlackboardComponent()))
    {
        BlackboardComp->SetValueAsEnum(TEXT("AIState"), static_cast<uint8>(CurrentAIState));
    }
    
    // 델리게이트 브로드캐스트
    FString StateNameString = UEnum::GetValueAsString(CurrentAIState);
    StateNameString = StateNameString.Replace(TEXT("EAIState::"), TEXT(""));
    OnAIStateChanged.Broadcast(StateNameString);
    
    UE_LOG(LogTemp, Log, TEXT("AI 상태 변경: %s -> %s"), 
           *UEnum::GetValueAsString(PreviousAIState), 
           *UEnum::GetValueAsString(CurrentAIState));
}

void ACustomAIController::StartBehaviorTree(UBehaviorTree* NewBehaviorTree)
{
    if (!NewBehaviorTree)
    {
        UE_LOG(LogTemp, Warning, TEXT("AI: 유효하지 않은 행동트리입니다."));
        return;
    }
    
    // 기존 행동트리 정지
    if (BehaviorTreeComponent && BehaviorTreeComponent->GetCurrentTree())
    {
        BehaviorTreeComponent->StopTree();
    }
    
    // 블랙보드 설정
    UBlackboardComponent* BlackboardComp = nullptr;
    if (NewBehaviorTree->BlackboardAsset)
    {
        UseBlackboard(NewBehaviorTree->BlackboardAsset, BlackboardComp);
    }
    else if (DefaultBlackboard)
    {
        UseBlackboard(DefaultBlackboard, BlackboardComp);
    }
    
    // 새 행동트리 시작
    if (BehaviorTreeComponent)
    {
        BehaviorTreeComponent->StartTree(*NewBehaviorTree);
        UE_LOG(LogTemp, Log, TEXT("AI: 행동트리 시작됨 - %s"), *NewBehaviorTree->GetName());
    }
    
    // 블랙보드 초기값 설정
    UpdateBlackboardValues();
}

void ACustomAIController::StopBehaviorTree()
{
    if (BehaviorTreeComponent)
    {
        BehaviorTreeComponent->StopTree();
        UE_LOG(LogTemp, Log, TEXT("AI: 행동트리 정지됨"));
    }
}

void ACustomAIController::SetTarget(APawn* NewTarget)
{
    LastKnownTarget = NewTarget;
    
    if (UBlackboardComponent* BlackboardComp = const_cast<UBlackboardComponent*>(GetBlackboardComponent()))
    {
        BlackboardComp->SetValueAsObject(TEXT("TargetActor"), NewTarget);
        
        if (NewTarget)
        {
            LastKnownTargetLocation = NewTarget->GetActorLocation();
            BlackboardComp->SetValueAsVector(TEXT("TargetLocation"), LastKnownTargetLocation);
            LastTargetSightTime = GetWorld()->GetTimeSeconds();
        }
    }
    
    // 델리게이트 브로드캐스트
    OnTargetPerceptionUpdated.Broadcast(NewTarget, IsValid(NewTarget));
}

APawn* ACustomAIController::GetTarget() const
{
    if (UBlackboardComponent* BlackboardComp = const_cast<UBlackboardComponent*>(GetBlackboardComponent()))
    {
        return Cast<APawn>(BlackboardComp->GetValueAsObject(TEXT("TargetActor")));
    }
    return LastKnownTarget;
}

void ACustomAIController::ClearTarget()
{
    SetTarget(nullptr);
    
    if (UBlackboardComponent* BlackboardComp = const_cast<UBlackboardComponent*>(GetBlackboardComponent()))
    {
        BlackboardComp->ClearValue(TEXT("TargetActor"));
        BlackboardComp->ClearValue(TEXT("TargetLocation"));
    }
}

void ACustomAIController::SetPatrolPoints(const TArray<FVector>& NewPatrolPoints)
{
    BehaviorSettings.PatrolPoints = NewPatrolPoints;
    CurrentPatrolIndex = 0;
    
    if (UBlackboardComponent* BlackboardComp = const_cast<UBlackboardComponent*>(GetBlackboardComponent()))
    {
        if (NewPatrolPoints.Num() > 0)
        {
            BlackboardComp->SetValueAsVector(TEXT("PatrolLocation"), NewPatrolPoints[0]);
        }
    }
}

void ACustomAIController::AddPatrolPoint(const FVector& NewPoint)
{
    BehaviorSettings.PatrolPoints.Add(NewPoint);
}

FVector ACustomAIController::GetNextPatrolPoint()
{
    if (BehaviorSettings.PatrolPoints.Num() == 0)
    {
        return GetRandomPatrolLocation();
    }
    
    CurrentPatrolIndex = (CurrentPatrolIndex + 1) % BehaviorSettings.PatrolPoints.Num();
    const FVector NextPoint = BehaviorSettings.PatrolPoints[CurrentPatrolIndex];
    
    if (UBlackboardComponent* BlackboardComp = const_cast<UBlackboardComponent*>(GetBlackboardComponent()))
    {
        BlackboardComp->SetValueAsVector(TEXT("PatrolLocation"), NextPoint);
    }
    
    return NextPoint;
}

void ACustomAIController::SetInvestigationLocation(const FVector& Location)
{
    if (UBlackboardComponent* BlackboardComp = const_cast<UBlackboardComponent*>(GetBlackboardComponent()))
    {
        BlackboardComp->SetValueAsVector(TEXT("InvestigationLocation"), Location);
    }
    
    // 조사 상태로 전환
    SetAIState(EAIState::Investigate);
    
    // 조사 타이머 설정
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimer(
            InvestigationTimerHandle,
            [this]() { SetAIState(EAIState::Patrol); },
            BehaviorSettings.InvestigationTime,
            false
        );
    }
}

void ACustomAIController::UpdateBehaviorSettings(const FAIBehaviorSettings& NewSettings)
{
    BehaviorSettings = NewSettings;
    
    // 지각 설정 업데이트
    if (SightConfig)
    {
        SightConfig->SightRadius = BehaviorSettings.SightRange;
        SightConfig->LoseSightRadius = BehaviorSettings.SightRange + 200.0f;
    }
    
    if (HearingConfig)
    {
        HearingConfig->HearingRange = BehaviorSettings.HearingRange;
    }
    
    // AI 지각 컴포넌트에 변경사항 적용
    if (AIPerceptionComponent)
    {
        AIPerceptionComponent->ConfigureSense(*SightConfig);
        AIPerceptionComponent->ConfigureSense(*HearingConfig);
    }
}

void ACustomAIController::PrintAIStatus() const
{
    UE_LOG(LogTemp, Log, TEXT("=== AI 상태 정보 ==="));
    UE_LOG(LogTemp, Log, TEXT("현재 상태: %s"), *UEnum::GetValueAsString(CurrentAIState));
    UE_LOG(LogTemp, Log, TEXT("이전 상태: %s"), *UEnum::GetValueAsString(PreviousAIState));
    UE_LOG(LogTemp, Log, TEXT("타겟: %s"), LastKnownTarget ? *LastKnownTarget->GetName() : TEXT("없음"));
    UE_LOG(LogTemp, Log, TEXT("순찰 지점 수: %d"), BehaviorSettings.PatrolPoints.Num());
    UE_LOG(LogTemp, Log, TEXT("현재 순찰 인덱스: %d"), CurrentPatrolIndex);
    UE_LOG(LogTemp, Log, TEXT("홈 위치: %s"), *HomeLocation.ToString());
    UE_LOG(LogTemp, Log, TEXT("마지막 타겟 목격 시간: %.1f초 전"), 
           GetWorld()->GetTimeSeconds() - LastTargetSightTime);
    UE_LOG(LogTemp, Log, TEXT("=================="));
}

void ACustomAIController::OnPerceptionUpdated(const TArray<AActor*>& UpdatedActors)
{
    for (AActor* Actor : UpdatedActors)
    {
        if (!Actor)
        {
            continue;
        }
        
        FActorPerceptionBlueprintInfo PerceptionInfo;
        AIPerceptionComponent->GetActorsPerception(Actor, PerceptionInfo);
        
        for (const FAIStimulus& Stimulus : PerceptionInfo.LastSensedStimuli)
        {
            if (Stimulus.Type == UAISense::GetSenseID<UAISense_Sight>())
            {
                ProcessSightStimulus(Actor, Stimulus);
            }
            else if (Stimulus.Type == UAISense::GetSenseID<UAISense_Hearing>())
            {
                ProcessHearingStimulus(Actor, Stimulus);
            }
        }
    }
}

void ACustomAIController::OnTargetPerceptionInfoUpdated(const FActorPerceptionUpdateInfo& UpdateInfo)
{
    // 추가적인 타겟 정보 업데이트 로직
    if (UpdateInfo.Target.IsValid() && UpdateInfo.Target == LastKnownTarget)
    {
        // 현재 타겟에 대한 정보가 업데이트됨
        UpdateBlackboardValues();
    }
}

void ACustomAIController::UpdateAILogic(float DeltaTime)
{
    // 상태별 처리
    switch (CurrentAIState)
    {
        case EAIState::Idle:
            HandleIdleState();
            break;
        case EAIState::Patrol:
            HandlePatrolState();
            break;
        case EAIState::Investigate:
            HandleInvestigateState();
            break;
        case EAIState::Chase:
            HandleChaseState();
            break;
        case EAIState::Attack:
            HandleAttackState();
            break;
        case EAIState::Search:
            HandleSearchState();
            break;
        case EAIState::Return:
            HandleReturnState();
            break;
    }
    
    // 블랙보드 업데이트
    UpdateBlackboardValues();
}

void ACustomAIController::HandleIdleState()
{
    // 타겟이 있으면 추격 상태로 전환
    if (ShouldTransitionToChase())
    {
        SetAIState(EAIState::Chase);
        return;
    }
    
    // 조사할 곳이 있으면 조사 상태로 전환
    if (ShouldTransitionToInvestigate())
    {
        SetAIState(EAIState::Investigate);
        return;
    }
    
    // 기본적으로 순찰 상태로 전환
    SetAIState(EAIState::Patrol);
}

void ACustomAIController::HandlePatrolState()
{
    if (ShouldTransitionToChase())
    {
        SetAIState(EAIState::Chase);
        return;
    }
    
    if (ShouldTransitionToInvestigate())
    {
        SetAIState(EAIState::Investigate);
        return;
    }
}

void ACustomAIController::HandleInvestigateState()
{
    if (ShouldTransitionToChase())
    {
        SetAIState(EAIState::Chase);
        return;
    }
    
    // 조사 시간이 지나면 순찰로 복귀
    // (타이머로 처리되므로 여기서는 추가 로직 없음)
}

void ACustomAIController::HandleChaseState()
{
    if (ShouldTransitionToAttack())
    {
        SetAIState(EAIState::Attack);
        return;
    }
    
    // 타겟을 놓치면 탐색 상태로 전환
    if (!IsTargetInSight() && ShouldTransitionToSearch())
    {
        SetAIState(EAIState::Search);
        return;
    }
}

void ACustomAIController::HandleAttackState()
{
    // 타겟이 공격 범위를 벗어나면 추격으로 전환
    if (!ShouldTransitionToAttack())
    {
        SetAIState(EAIState::Chase);
        return;
    }
}

void ACustomAIController::HandleSearchState()
{
    if (ShouldTransitionToChase())
    {
        SetAIState(EAIState::Chase);
        return;
    }
    
    // 탐색 시간이 지나면 복귀
    if (ShouldTransitionToReturn())
    {
        SetAIState(EAIState::Return);
    }
}

void ACustomAIController::HandleReturnState()
{
    if (ShouldTransitionToChase())
    {
        SetAIState(EAIState::Chase);
        return;
    }
    
    // 홈 위치에 도착하면 순찰 상태로
    const float DistanceToHome = FVector::Dist(GetPawn()->GetActorLocation(), HomeLocation);
    if (DistanceToHome < 100.0f)
    {
        SetAIState(EAIState::Patrol);
    }
}

void ACustomAIController::ProcessSightStimulus(AActor* Actor, const FAIStimulus& Stimulus)
{
    APawn* PerceivedPawn = Cast<APawn>(Actor);
    if (!PerceivedPawn)
    {
        return;
    }
    
    if (Stimulus.WasSuccessfullySensed())
    {
        // 타겟 발견
        SetTarget(PerceivedPawn);
        
        if (bDebugMode)
        {
            UE_LOG(LogTemp, Log, TEXT("AI: 타겟 발견됨 - %s"), *PerceivedPawn->GetName());
        }
    }
    else
    {
        // 타겟 놓침
        if (LastKnownTarget == PerceivedPawn)
        {
            // 마지막으로 본 위치 기록
            if (UBlackboardComponent* BlackboardComp = const_cast<UBlackboardComponent*>(GetBlackboardComponent()))
            {
                BlackboardComp->SetValueAsVector(TEXT("LastKnownTargetLocation"), LastKnownTargetLocation);
            }
            
            if (bDebugMode)
            {
                UE_LOG(LogTemp, Log, TEXT("AI: 타겟을 놓쳤습니다 - %s"), *PerceivedPawn->GetName());
            }
        }
    }
}

void ACustomAIController::ProcessHearingStimulus(AActor* Actor, const FAIStimulus& Stimulus)
{
    if (!BehaviorSettings.bCanHearFootsteps)
    {
        return;
    }
    
    // 소리를 들었을 때 조사 위치 설정
    SetInvestigationLocation(Stimulus.StimulusLocation);
    
    if (bDebugMode)
    {
        UE_LOG(LogTemp, Log, TEXT("AI: 소리 감지됨 - %s"), *Stimulus.StimulusLocation.ToString());
    }
}

void ACustomAIController::UpdateBlackboardValues()
{
    UBlackboardComponent* BlackboardComp = GetBlackboardComponent();
    if (!BlackboardComp)
    {
        return;
    }
    
    // AI 상태 업데이트
    BlackboardComp->SetValueAsEnum(TEXT("AIState"), static_cast<uint8>(CurrentAIState));
    
    // 홈 위치 업데이트
    BlackboardComp->SetValueAsVector(TEXT("HomeLocation"), HomeLocation);
    
    // 타겟 관련 정보 업데이트
    if (LastKnownTarget && IsValid(LastKnownTarget))
    {
        BlackboardComp->SetValueAsObject(TEXT("TargetActor"), LastKnownTarget);
        LastKnownTargetLocation = LastKnownTarget->GetActorLocation();
        BlackboardComp->SetValueAsVector(TEXT("TargetLocation"), LastKnownTargetLocation);
        
        // 타겟과의 거리
        const float DistanceToTarget = GetDistanceToTarget();
        BlackboardComp->SetValueAsFloat(TEXT("DistanceToTarget"), DistanceToTarget);
        
        // 타겟이 시야에 있는지
        BlackboardComp->SetValueAsBool(TEXT("CanSeeTarget"), IsTargetInSight());
    }
    
    // 순찰 위치 업데이트
    if (BehaviorSettings.PatrolPoints.Num() > 0)
    {
        const FVector CurrentPatrolPoint = BehaviorSettings.PatrolPoints[CurrentPatrolIndex];
        BlackboardComp->SetValueAsVector(TEXT("PatrolLocation"), CurrentPatrolPoint);
    }
}

void ACustomAIController::DrawAIDebugInfo() const
{
    if (!GetWorld() || !GetPawn())
    {
        return;
    }
    
    const FVector ActorLocation = GetPawn()->GetActorLocation();
    const FVector ActorForward = GetPawn()->GetActorForwardVector();
    
    // 시야 범위 표시
    DrawDebugCone(GetWorld(), ActorLocation, ActorForward, BehaviorSettings.SightRange, 
                  FMath::DegreesToRadians(SightConfig->PeripheralVisionAngleDegrees), 
                  FMath::DegreesToRadians(SightConfig->PeripheralVisionAngleDegrees), 
                  12, FColor::Yellow, false, -1.0f, 0, 2.0f);
    
    // 청각 범위 표시
    DrawDebugSphere(GetWorld(), ActorLocation, BehaviorSettings.HearingRange, 24, 
                    FColor::Blue, false, -1.0f, 0, 1.0f);
    
    // 순찰 지점들 표시
    for (int32 i = 0; i < BehaviorSettings.PatrolPoints.Num(); ++i)
    {
        const FVector& PatrolPoint = BehaviorSettings.PatrolPoints[i];
        const FColor PointColor = (i == CurrentPatrolIndex) ? FColor::Green : FColor::White;
        
        DrawDebugSphere(GetWorld(), PatrolPoint, 50.0f, 12, PointColor, false, -1.0f, 0, 3.0f);
        DrawDebugString(GetWorld(), PatrolPoint + FVector(0, 0, 100), 
                       FString::Printf(TEXT("순찰점 %d"), i), nullptr, PointColor, -1.0f);
    }
    
    // 타겟 연결선
    if (LastKnownTarget && IsValid(LastKnownTarget))
    {
        const FVector TargetLocation = LastKnownTarget->GetActorLocation();
        const FColor LineColor = IsTargetInSight() ? FColor::Red : FColor::Orange;
        
        DrawDebugLine(GetWorld(), ActorLocation, TargetLocation, LineColor, false, -1.0f, 0, 3.0f);
        DrawDebugSphere(GetWorld(), TargetLocation, 75.0f, 12, LineColor, false, -1.0f, 0, 2.0f);
    }
    
    // AI 상태 표시
    const FString StateString = UEnum::GetValueAsString(CurrentAIState).Replace(TEXT("EAIState::"), TEXT(""));
    DrawDebugString(GetWorld(), ActorLocation + FVector(0, 0, 150), StateString, 
                    nullptr, FColor::Cyan, -1.0f);
}

bool ACustomAIController::IsTargetInSight() const
{
    if (!LastKnownTarget || !IsValid(LastKnownTarget))
    {
        return false;
    }
    
    FActorPerceptionBlueprintInfo PerceptionInfo;
    AIPerceptionComponent->GetActorsPerception(LastKnownTarget, PerceptionInfo);
    
    for (const FAIStimulus& Stimulus : PerceptionInfo.LastSensedStimuli)
    {
        if (Stimulus.Type == UAISense::GetSenseID<UAISense_Sight>() && 
            Stimulus.WasSuccessfullySensed())
        {
            return true;
        }
    }
    
    return false;
}

bool ACustomAIController::IsTargetInRange(float Range) const
{
    return GetDistanceToTarget() <= Range;
}

float ACustomAIController::GetDistanceToTarget() const
{
    if (!LastKnownTarget || !IsValid(LastKnownTarget) || !GetPawn())
    {
        return FLT_MAX;
    }
    
    return FVector::Dist(GetPawn()->GetActorLocation(), LastKnownTarget->GetActorLocation());
}

FVector ACustomAIController::GetRandomPatrolLocation() const
{
    if (!GetPawn())
    {
        return HomeLocation;
    }
    
    // 홈 위치 주변의 랜덤한 위치 생성
    const FVector RandomDirection = FMath::VRand() * BehaviorSettings.PatrolRadius;
    FVector RandomLocation = HomeLocation + RandomDirection;
    RandomLocation.Z = HomeLocation.Z; // Z축은 홈 위치와 동일하게 유지
    
    // 네비게이션 메시 상의 유효한 위치로 조정
    if (UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld()))
    {
        FNavLocation NavLocation;
        if (NavSystem->ProjectPointToNavigation(RandomLocation, NavLocation, FVector(100, 100, 100)))
        {
            return NavLocation.Location;
        }
    }
    
    return RandomLocation;
}

bool ACustomAIController::ShouldTransitionToChase() const
{
    return LastKnownTarget && IsValid(LastKnownTarget) && IsTargetInSight();
}

bool ACustomAIController::ShouldTransitionToAttack() const
{
    return ShouldTransitionToChase() && IsTargetInRange(200.0f); // 공격 범위 200 units
}

bool ACustomAIController::ShouldTransitionToInvestigate() const
{
    if (UBlackboardComponent* BlackboardComp = const_cast<UBlackboardComponent*>(GetBlackboardComponent()))
    {
        const FVector InvestigationLocation = BlackboardComp->GetValueAsVector(TEXT("InvestigationLocation"));
        return !InvestigationLocation.IsZero();
    }
    return false;
}

bool ACustomAIController::ShouldTransitionToSearch() const
{
    // 타겟을 놓친 지 얼마 안 된 경우에만 탐색
    const float TimeSinceLastSight = GetWorld()->GetTimeSeconds() - LastTargetSightTime;
    return TimeSinceLastSight < 2.0f && !LastKnownTargetLocation.IsZero();
}

bool ACustomAIController::ShouldTransitionToReturn() const
{
    // 탐색 시간이 지났거나 홈에서 너무 멀리 떨어진 경우
    const float DistanceToHome = FVector::Dist(GetPawn()->GetActorLocation(), HomeLocation);
    return DistanceToHome > BehaviorSettings.PatrolRadius * 1.5f;
}