#include "InteractionSystem.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "DrawDebugHelpers.h"

UInteractionComponent::UInteractionComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    
    // 인터랙션 감지 구체 생성
    InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
    InteractionSphere->SetSphereRadius(200.0f);
    InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    InteractionSphere->SetGenerateOverlapEvents(true);
    
    // 기본 설정
    InteractionRange = 200.0f;
    bAutoSelectTarget = true;
    bRequireLineOfSight = true;
    LineOfSightCheckInterval = 0.2f;
    bDebugMode = false;
    
    // 현재 상태 초기화
    CurrentTarget = nullptr;
    bIsInteracting = false;
    InteractionStartTime = 0.0f;
    RequiredInteractionTime = 0.0f;
    LastLineOfSightCheck = 0.0f;
}

void UInteractionComponent::BeginPlay()
{
    Super::BeginPlay();
    
    // 컴포넌트가 액터에 연결되어 있다면 루트 컴포넌트로 설정
    if (AActor* Owner = GetOwner())
    {
        if (USceneComponent* RootComp = Owner->GetRootComponent())
        {
            InteractionSphere->AttachToComponent(RootComp, FAttachmentTransformRules::KeepWorldTransform);
        }
    }
    
    // 오버랩 이벤트 바인딩
    InteractionSphere->OnComponentBeginOverlap.AddDynamic(this, &UInteractionComponent::OnInteractionSphereBeginOverlap);
    InteractionSphere->OnComponentEndOverlap.AddDynamic(this, &UInteractionComponent::OnInteractionSphereEndOverlap);
    
    // 주기적 시선 체크 시작
    if (bRequireLineOfSight && GetWorld())
    {
        GetWorld()->GetTimerManager().SetTimer(
            LineOfSightTimerHandle, 
            this, 
            &UInteractionComponent::PerformLineOfSightCheck, 
            LineOfSightCheckInterval, 
            true
        );
    }
}

void UInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // 타이머 정리
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(LineOfSightTimerHandle);
        GetWorld()->GetTimerManager().ClearTimer(InteractionTimerHandle);
    }
    
    // 진행 중인 인터랙션 취소
    if (bIsInteracting)
    {
        CancelInteraction();
    }
    
    Super::EndPlay(EndPlayReason);
}

void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // 자동 타겟 선택 (가장 가까운 인터랙션 가능 오브젝트)
    if (bAutoSelectTarget && !bIsInteracting)
    {
        AActor* BestTarget = FindBestInteractionTarget();
        if (BestTarget != CurrentTarget)
        {
            // 이전 타겟에게 범위 벗어남 알림
            if (CurrentTarget && CurrentTarget->Implements<UInteractableObject>())
            {
                IInteractableObject::Execute_OnPlayerExitRange(CurrentTarget, Cast<APawn>(GetOwner()));
            }
            
            CurrentTarget = BestTarget;
            
            // 새 타겟에게 범위 진입 알림
            if (CurrentTarget && CurrentTarget->Implements<UInteractableObject>())
            {
                IInteractableObject::Execute_OnPlayerEnterRange(CurrentTarget, Cast<APawn>(GetOwner()));
            }
            
            // 델리게이트 브로드캐스트
            OnInteractionStateChanged.Broadcast(CurrentTarget, CurrentTarget != nullptr);
        }
    }

    // 디버그 드로우
    if (bDebugMode)
    {
        DrawInteractionDebug();
    }
}

bool UInteractionComponent::StartInteraction(AActor* TargetActor)
{
    // 이미 인터랙션 중이면 취소
    if (bIsInteracting)
    {
        CancelInteraction();
    }

    // 타겟 결정 (매개변수가 없으면 현재 타겟 사용)
    AActor* InteractionTarget = TargetActor ? TargetActor : CurrentTarget;
    if (!InteractionTarget)
    {
        UE_LOG(LogTemp, Warning, TEXT("InteractionSystem: 인터랙션 대상이 없습니다."));
        return false;
    }

    // 인터랙션 가능 여부 확인
    if (!InteractionTarget->Implements<UInteractableObject>())
    {
        UE_LOG(LogTemp, Warning, TEXT("InteractionSystem: 대상이 IInteractableObject를 구현하지 않습니다."));
        return false;
    }

    APawn* OwnerPawn = Cast<APawn>(GetOwner());
    if (!IInteractableObject::Execute_CanInteract(InteractionTarget, OwnerPawn))
    {
        UE_LOG(LogTemp, Log, TEXT("InteractionSystem: 현재 인터랙션할 수 없는 상태입니다."));
        return false;
    }

    // 거리 확인
    const float DistanceToTarget = FVector::Dist(GetOwner()->GetActorLocation(), InteractionTarget->GetActorLocation());
    if (DistanceToTarget > InteractionRange)
    {
        UE_LOG(LogTemp, Warning, TEXT("InteractionSystem: 인터랙션 범위를 벗어났습니다. (%.1f / %.1f)"), 
               DistanceToTarget, InteractionRange);
        return false;
    }

    // 시선 체크
    if (bRequireLineOfSight && !HasLineOfSightToTarget(InteractionTarget))
    {
        UE_LOG(LogTemp, Log, TEXT("InteractionSystem: 대상이 시야에 없습니다."));
        return false;
    }

    // 인터랙션 데이터 가져오기
    const FInteractionData InteractionData = IInteractableObject::Execute_GetInteractionData(InteractionTarget);
    
    // 인터랙션 상태 설정
    CurrentTarget = InteractionTarget;
    bIsInteracting = true;
    InteractionStartTime = GetWorld()->GetTimeSeconds();
    RequiredInteractionTime = InteractionData.InteractionTime;

    // 인터랙션 시작 알림
    IInteractableObject::Execute_OnInteractionStart(CurrentTarget, OwnerPawn);

    // 시간이 필요한 인터랙션인 경우 타이머 설정
    if (RequiredInteractionTime > 0.0f)
    {
        GetWorld()->GetTimerManager().SetTimer(
            InteractionTimerHandle,
            this,
            &UInteractionComponent::CompleteInteraction,
            RequiredInteractionTime,
            false
        );
        
        UE_LOG(LogTemp, Log, TEXT("InteractionSystem: %.1f초 인터랙션 시작 - %s"), 
               RequiredInteractionTime, *InteractionTarget->GetName());
    }
    else
    {
        // 즉시 완료
        CompleteInteraction();
    }

    return true;
}

void UInteractionComponent::CancelInteraction()
{
    if (!bIsInteracting || !CurrentTarget)
    {
        return;
    }

    // 타이머 정리
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(InteractionTimerHandle);
    }

    // 인터랙션 취소 알림
    if (CurrentTarget->Implements<UInteractableObject>())
    {
        IInteractableObject::Execute_OnInteractionCancel(CurrentTarget, Cast<APawn>(GetOwner()));
    }

    UE_LOG(LogTemp, Log, TEXT("InteractionSystem: 인터랙션 취소됨 - %s"), *CurrentTarget->GetName());

    // 상태 리셋
    bIsInteracting = false;
    InteractionStartTime = 0.0f;
    RequiredInteractionTime = 0.0f;
}

TArray<AActor*> UInteractionComponent::GetInteractableActorsInRange() const
{
    return InteractableActorsInRange;
}

float UInteractionComponent::GetInteractionProgress() const
{
    if (!bIsInteracting || RequiredInteractionTime <= 0.0f)
    {
        return 0.0f;
    }

    const float ElapsedTime = GetWorld()->GetTimeSeconds() - InteractionStartTime;
    return FMath::Clamp(ElapsedTime / RequiredInteractionTime, 0.0f, 1.0f);
}

void UInteractionComponent::SetInteractionRange(float NewRange)
{
    InteractionRange = FMath::Max(NewRange, 50.0f);
    InteractionSphere->SetSphereRadius(InteractionRange);
}

void UInteractionComponent::OnInteractionSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                                          UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
                                                          const FHitResult& SweepResult)
{
    // 자기 자신 제외
    if (OtherActor == GetOwner())
    {
        return;
    }

    // 인터랙션 가능 오브젝트인지 확인
    if (OtherActor && OtherActor->Implements<UInteractableObject>())
    {
        InteractableActorsInRange.AddUnique(OtherActor);
        
        if (bDebugMode)
        {
            UE_LOG(LogTemp, Log, TEXT("InteractionSystem: 인터랙션 범위 진입 - %s"), *OtherActor->GetName());
        }
    }
}

void UInteractionComponent::OnInteractionSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                                        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    if (OtherActor)
    {
        InteractableActorsInRange.Remove(OtherActor);
        
        // 현재 타겟이 범위를 벗어났으면 null로 설정
        if (CurrentTarget == OtherActor)
        {
            if (CurrentTarget->Implements<UInteractableObject>())
            {
                IInteractableObject::Execute_OnPlayerExitRange(CurrentTarget, Cast<APawn>(GetOwner()));
            }
            
            CurrentTarget = nullptr;
            OnInteractionStateChanged.Broadcast(nullptr, false);
        }

        if (bDebugMode)
        {
            UE_LOG(LogTemp, Log, TEXT("InteractionSystem: 인터랙션 범위 이탈 - %s"), *OtherActor->GetName());
        }
    }
}

AActor* UInteractionComponent::FindBestInteractionTarget() const
{
    if (InteractableActorsInRange.Num() == 0)
    {
        return nullptr;
    }

    AActor* BestTarget = nullptr;
    float BestScore = -1.0f;
    const FVector OwnerLocation = GetOwner()->GetActorLocation();
    const FVector OwnerForward = GetOwner()->GetActorForwardVector();

    for (AActor* InteractableActor : InteractableActorsInRange)
    {
        if (!IsValid(InteractableActor))
        {
            continue;
        }

        // 인터랙션 가능 여부 확인
        if (!IInteractableObject::Execute_CanInteract(InteractableActor, Cast<APawn>(GetOwner())))
        {
            continue;
        }

        // 점수 계산 (거리 + 각도)
        const FVector TargetLocation = InteractableActor->GetActorLocation();
        const float Distance = FVector::Dist(OwnerLocation, TargetLocation);
        const FVector DirectionToTarget = (TargetLocation - OwnerLocation).GetSafeNormal();
        const float DotProduct = FVector::DotProduct(OwnerForward, DirectionToTarget);

        // 거리가 가깝고, 정면에 가까울수록 높은 점수
        const float DistanceScore = 1.0f - (Distance / InteractionRange);
        const float AngleScore = (DotProduct + 1.0f) * 0.5f; // -1~1을 0~1로 변환
        const float TotalScore = DistanceScore * 0.7f + AngleScore * 0.3f;

        if (TotalScore > BestScore)
        {
            BestScore = TotalScore;
            BestTarget = InteractableActor;
        }
    }

    return BestTarget;
}

bool UInteractionComponent::HasLineOfSightToTarget(AActor* Target) const
{
    if (!Target || !GetWorld())
    {
        return false;
    }

    const FVector StartLocation = GetOwner()->GetActorLocation();
    const FVector EndLocation = Target->GetActorLocation();
    
    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(GetOwner());
    QueryParams.AddIgnoredActor(Target);
    QueryParams.bTraceComplex = false;
    
    FHitResult HitResult;
    const bool bHit = GetWorld()->LineTraceSingleByChannel(
        HitResult,
        StartLocation,
        EndLocation,
        ECC_Visibility,
        QueryParams
    );
    
    return !bHit; // 충돌하지 않았으면 시야가 확보됨
}

void UInteractionComponent::CompleteInteraction()
{
    if (!bIsInteracting || !CurrentTarget)
    {
        return;
    }

    APawn* OwnerPawn = Cast<APawn>(GetOwner());
    
    // 인터랙션 완료 알림
    if (CurrentTarget->Implements<UInteractableObject>())
    {
        IInteractableObject::Execute_OnInteractionComplete(CurrentTarget, OwnerPawn);
    }

    // 인터랙션 데이터 가져오기
    const FInteractionData InteractionData = IInteractableObject::Execute_GetInteractionData(CurrentTarget);
    
    // 델리게이트 브로드캐스트
    OnInteractionComplete.Broadcast(OwnerPawn, CurrentTarget, InteractionData.InteractionType);

    UE_LOG(LogTemp, Log, TEXT("InteractionSystem: 인터랙션 완료 - %s"), *CurrentTarget->GetName());

    // 상태 리셋
    bIsInteracting = false;
    InteractionStartTime = 0.0f;
    RequiredInteractionTime = 0.0f;
}

void UInteractionComponent::PerformLineOfSightCheck()
{
    // 현재 타겟에 대한 시선 체크만 수행 (성능 최적화)
    if (CurrentTarget && bRequireLineOfSight)
    {
        if (!HasLineOfSightToTarget(CurrentTarget))
        {
            // 시선이 차단되면 인터랙션 취소
            if (bIsInteracting)
            {
                CancelInteraction();
            }
            
            // 현재 타겟에서 제외
            if (CurrentTarget->Implements<UInteractableObject>())
            {
                IInteractableObject::Execute_OnPlayerExitRange(CurrentTarget, Cast<APawn>(GetOwner()));
            }
            CurrentTarget = nullptr;
            OnInteractionStateChanged.Broadcast(nullptr, false);
        }
    }
}

void UInteractionComponent::DrawInteractionDebug() const
{
    if (!GetWorld() || !bDebugMode)
    {
        return;
    }

    const FVector OwnerLocation = GetOwner()->GetActorLocation();
    
    // 인터랙션 범위 표시
    DrawDebugSphere(GetWorld(), OwnerLocation, InteractionRange, 24, FColor::Green, false, -1.0f, 0, 2.0f);
    
    // 범위 내 인터랙션 오브젝트들 표시
    for (AActor* InteractableActor : InteractableActorsInRange)
    {
        if (IsValid(InteractableActor))
        {
            const FVector TargetLocation = InteractableActor->GetActorLocation();
            const FColor LineColor = (InteractableActor == CurrentTarget) ? FColor::Yellow : FColor::Blue;
            
            DrawDebugLine(GetWorld(), OwnerLocation, TargetLocation, LineColor, false, -1.0f, 0, 3.0f);
            DrawDebugSphere(GetWorld(), TargetLocation, 50.0f, 12, LineColor, false, -1.0f, 0, 2.0f);
        }
    }
    
    // 인터랙션 진행도 표시 (진행 중인 경우)
    if (bIsInteracting && RequiredInteractionTime > 0.0f)
    {
        const float Progress = GetInteractionProgress();
        const FVector BarStart = OwnerLocation + FVector(0, 0, 100);
        const FVector BarEnd = BarStart + FVector(100, 0, 0);
        const FVector ProgressEnd = FMath::Lerp(BarStart, BarEnd, Progress);
        
        DrawDebugLine(GetWorld(), BarStart, BarEnd, FColor::White, false, -1.0f, 0, 5.0f);
        DrawDebugLine(GetWorld(), BarStart, ProgressEnd, FColor::Orange, false, -1.0f, 0, 8.0f);
    }
}