#include "ObjectPoolComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

UObjectPoolComponent::UObjectPoolComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    
    InitialPoolSize = 10;   // 작게 시작
    MaxPoolSize = 100;      // 대부분의 경우에 충분할 것
    bAutoReturnCheck = true;
    AutoReturnCheckInterval = 1.0f;  // 매초마다 체크
    bDebugMode = false;
    
    TotalAllocations = 0;
    LastAutoCheckTime = 0.0f;
    
    // NOTE: 나중에 풀 워밍 기능 추가 할지도
    // bPreWarmPool = false;
}

void UObjectPoolComponent::BeginPlay()
{
    Super::BeginPlay();
    
    // 풀이 설정되어 있으면 자동 초기화
    if (PooledObjectClass)
    {
        InitializePool(PooledObjectClass, InitialPoolSize, MaxPoolSize);
        
        // 프리워밍으로 성능 최적화
        PrewarmPool();
    }
}

void UObjectPoolComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // 모든 오브젝트 정리 (메모리 누수 방지)
    for (AActor* Actor : PooledObjects)
    {
        if (IsValid(Actor))
        {
            Actor->Destroy();
        }
    }
    
    for (AActor* Actor : ActiveObjects)
    {
        if (IsValid(Actor))
        {
            Actor->Destroy();
        }
    }
    
    PooledObjects.Empty();
    ActiveObjects.Empty();
    
    Super::EndPlay(EndPlayReason);
}

void UObjectPoolComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // 자동 반환 체크 (설정된 간격마다)
    if (bAutoReturnCheck)
    {
        const float CurrentTime = GetWorld()->GetTimeSeconds();
        if (CurrentTime - LastAutoCheckTime >= AutoReturnCheckInterval)
        {
            CheckAutoReturn();
            LastAutoCheckTime = CurrentTime;
        }
    }

    // 디버그 정보 출력
    if (bDebugMode && GEngine)
    {
        const FPoolStats Stats = GetPoolStats();
        FString DebugString = FString::Printf(
            TEXT("Pool: %d Active, %d Pooled, %.1f%% 사용률"), 
            Stats.ActiveObjects, 
            Stats.PooledObjects,
            Stats.PoolUtilization * 100.0f
        );
        GEngine->AddOnScreenDebugMessage(-1, 0.0f, FColor::Cyan, DebugString);
    }
}

void UObjectPoolComponent::InitializePool(TSubclassOf<AActor> ObjectClass, int32 NewInitialPoolSize, int32 NewMaxPoolSize)
{
    if (!ObjectClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("ObjectPool: 유효하지 않은 오브젝트 클래스입니다."));
        return;
    }

    PooledObjectClass = ObjectClass;
    this->InitialPoolSize = FMath::Clamp(NewInitialPoolSize, 1, NewMaxPoolSize);
    this->MaxPoolSize = FMath::Max(NewMaxPoolSize, this->InitialPoolSize);

    // 기존 풀 정리
    for (AActor* Actor : PooledObjects)
    {
        if (IsValid(Actor))
        {
            Actor->Destroy();
        }
    }
    PooledObjects.Empty();

    // 초기 풀 생성 (미리 할당으로 런타임 성능 향상)
    PooledObjects.Reserve(this->InitialPoolSize);
    for (int32 i = 0; i < this->InitialPoolSize; ++i)
    {
        AActor* NewActor = CreateNewObject();
        if (NewActor)
        {
            PooledObjects.Add(NewActor);
        }
    }

    UE_LOG(LogTemp, Log, TEXT("ObjectPool: 풀 초기화 완료 - %d 개 오브젝트 사전 생성"), 
           PooledObjects.Num());
}

AActor* UObjectPoolComponent::RentObject(const FVector& SpawnLocation, const FRotator& SpawnRotation)
{
    AActor* RentedObject = nullptr;

    // 풀에서 사용 가능한 오브젝트 찾기
    if (PooledObjects.Num() > 0)
    {
        RentedObject = PooledObjects.Pop(EAllowShrinking::No); // 끝에서 제거 (O(1) 성능)
    }
    // 풀이 비어있으면 새로 생성 (최대 크기 제한 확인)
    else if (ActiveObjects.Num() + PooledObjects.Num() < MaxPoolSize)
    {
        RentedObject = CreateNewObject();
        if (!RentedObject)
        {
            UE_LOG(LogTemp, Error, TEXT("ObjectPool: 새 오브젝트 생성 실패"));
            return nullptr;
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("ObjectPool: 최대 풀 크기에 도달했습니다 (%d)"), MaxPoolSize);
        return nullptr;
    }

    // 오브젝트 활성화 및 위치 설정
    if (RentedObject)
    {
        RentedObject->SetActorLocation(SpawnLocation);
        RentedObject->SetActorRotation(SpawnRotation);
        RentedObject->SetActorHiddenInGame(false);
        RentedObject->SetActorEnableCollision(true);
        
        ActiveObjects.Add(RentedObject);
        ++TotalAllocations;

        // IPoolableObject 인터페이스 구현 확인 및 호출
        if (RentedObject->Implements<UPoolableObject>())
        {
            IPoolableObject::Execute_OnActivateFromPool(RentedObject);
        }

        if (bDebugMode)
        {
            UE_LOG(LogTemp, VeryVerbose, TEXT("ObjectPool: 오브젝트 대여됨 - %s"), 
                   *RentedObject->GetName());
        }
    }

    return RentedObject;
}

bool UObjectPoolComponent::ReturnObject(AActor* Object)
{
    if (!IsValid(Object))
    {
        return false;
    }

    // 활성 오브젝트 목록에서 제거
    const int32 RemovedCount = ActiveObjects.RemoveSingle(Object);
    if (RemovedCount == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("ObjectPool: 활성 목록에 없는 오브젝트 반환 시도 - %s"), 
               *Object->GetName());
        return false;
    }

    // 오브젝트 리셋 및 비활성화
    ResetPooledObject(Object);
    
    // IPoolableObject 인터페이스 구현 확인 및 호출
    if (Object->Implements<UPoolableObject>())
    {
        IPoolableObject::Execute_OnReturnToPool(Object);
    }

    // 풀로 반환 (풀이 가득 차지 않은 경우만)
    if (PooledObjects.Num() < MaxPoolSize)
    {
        PooledObjects.Add(Object);
        
        if (bDebugMode)
        {
            UE_LOG(LogTemp, VeryVerbose, TEXT("ObjectPool: 오브젝트 풀로 반환됨 - %s"), 
                   *Object->GetName());
        }
    }
    else
    {
        // 풀이 가득 찬 경우 오브젝트 파괴 (메모리 최적화)
        Object->Destroy();
        
        if (bDebugMode)
        {
            UE_LOG(LogTemp, VeryVerbose, TEXT("ObjectPool: 풀이 가득 차서 오브젝트 파괴됨 - %s"), 
                   *Object->GetName());
        }
    }

    return true;
}

void UObjectPoolComponent::ReturnAllActiveObjects()
{
    // 역순으로 반환 (배열 수정 중 안전성 확보)
    for (int32 i = ActiveObjects.Num() - 1; i >= 0; --i)
    {
        if (IsValid(ActiveObjects[i]))
        {
            ReturnObject(ActiveObjects[i]);
        }
    }
    
    UE_LOG(LogTemp, Log, TEXT("ObjectPool: 모든 활성 오브젝트가 풀로 반환되었습니다."));
}

void UObjectPoolComponent::ResizePool(int32 NewSize)
{
    NewSize = FMath::Clamp(NewSize, 1, MaxPoolSize);
    
    const int32 CurrentPoolSize = PooledObjects.Num();
    
    if (NewSize > CurrentPoolSize)
    {
        // 풀 확장
        const int32 ObjectsToAdd = NewSize - CurrentPoolSize;
        for (int32 i = 0; i < ObjectsToAdd; ++i)
        {
            AActor* NewObject = CreateNewObject();
            if (NewObject)
            {
                PooledObjects.Add(NewObject);
            }
        }
        UE_LOG(LogTemp, Log, TEXT("ObjectPool: 풀 크기 확장됨 %d -> %d"), CurrentPoolSize, PooledObjects.Num());
    }
    else if (NewSize < CurrentPoolSize)
    {
        // 풀 축소 (끝에서부터 제거)
        const int32 ObjectsToRemove = CurrentPoolSize - NewSize;
        for (int32 i = 0; i < ObjectsToRemove && PooledObjects.Num() > 0; ++i)
        {
            AActor* ObjectToRemove = PooledObjects.Pop();
            if (IsValid(ObjectToRemove))
            {
                ObjectToRemove->Destroy();
            }
        }
        UE_LOG(LogTemp, Log, TEXT("ObjectPool: 풀 크기 축소됨 %d -> %d"), CurrentPoolSize, PooledObjects.Num());
    }
}

FPoolStats UObjectPoolComponent::GetPoolStats() const
{
    FPoolStats Stats;
    Stats.TotalObjects = PooledObjects.Num() + ActiveObjects.Num();
    Stats.ActiveObjects = ActiveObjects.Num();
    Stats.PooledObjects = PooledObjects.Num();
    Stats.TotalAllocations = TotalAllocations;
    Stats.PoolUtilization = Stats.TotalObjects > 0 ? 
        static_cast<float>(Stats.ActiveObjects) / static_cast<float>(Stats.TotalObjects) : 0.0f;
    
    return Stats;
}

void UObjectPoolComponent::PrewarmPool()
{
    if (!PooledObjectClass)
    {
        return;
    }

    // CPU 캐시 워밍업을 위해 모든 풀된 오브젝트를 한 번씩 활성화
    TArray<AActor*> TempActiveObjects;
    TempActiveObjects.Reserve(PooledObjects.Num());
    
    for (AActor* PooledObject : PooledObjects)
    {
        if (IsValid(PooledObject))
        {
            AActor* RentedObject = RentObject();
            if (RentedObject)
            {
                TempActiveObjects.Add(RentedObject);
            }
        }
    }
    
    // 모든 오브젝트를 다시 풀로 반환
    for (AActor* TempObject : TempActiveObjects)
    {
        ReturnObject(TempObject);
    }
    
    UE_LOG(LogTemp, Log, TEXT("ObjectPool: 풀 프리워밍 완료 - %d 개 오브젝트"), TempActiveObjects.Num());
}

void UObjectPoolComponent::OptimizeMemory()
{
    // 사용하지 않는 오브젝트 중 일부 제거 (메모리 최적화)
    const int32 TargetPoolSize = FMath::Max(InitialPoolSize, ActiveObjects.Num());
    const int32 ExcessObjects = PooledObjects.Num() - TargetPoolSize;
    
    if (ExcessObjects > 0)
    {
        for (int32 i = 0; i < ExcessObjects; ++i)
        {
            if (PooledObjects.Num() > InitialPoolSize)
            {
                AActor* ObjectToDestroy = PooledObjects.Pop();
                if (IsValid(ObjectToDestroy))
                {
                    ObjectToDestroy->Destroy();
                }
            }
        }
        
        UE_LOG(LogTemp, Log, TEXT("ObjectPool: 메모리 최적화 완료 - %d 개 오브젝트 제거"), ExcessObjects);
    }
    
    // 배열 용량 최적화
    PooledObjects.Shrink();
    ActiveObjects.Shrink();
}

void UObjectPoolComponent::PrintDebugInfo() const
{
    const FPoolStats Stats = GetPoolStats();
    
    UE_LOG(LogTemp, Log, TEXT("=== ObjectPool 디버그 정보 ==="));
    UE_LOG(LogTemp, Log, TEXT("클래스: %s"), PooledObjectClass ? *PooledObjectClass->GetName() : TEXT("None"));
    UE_LOG(LogTemp, Log, TEXT("총 오브젝트: %d"), Stats.TotalObjects);
    UE_LOG(LogTemp, Log, TEXT("활성 오브젝트: %d"), Stats.ActiveObjects);
    UE_LOG(LogTemp, Log, TEXT("풀된 오브젝트: %d"), Stats.PooledObjects);
    UE_LOG(LogTemp, Log, TEXT("총 할당 횟수: %d"), Stats.TotalAllocations);
    UE_LOG(LogTemp, Log, TEXT("풀 사용률: %.1f%%"), Stats.PoolUtilization * 100.0f);
    UE_LOG(LogTemp, Log, TEXT("최대 풀 크기: %d"), MaxPoolSize);
    UE_LOG(LogTemp, Log, TEXT("자동 반환 체크: %s"), bAutoReturnCheck ? TEXT("활성") : TEXT("비활성"));
    UE_LOG(LogTemp, Log, TEXT("============================"));
}

AActor* UObjectPoolComponent::CreateNewObject()
{
    if (!PooledObjectClass || !GetWorld())
    {
        return nullptr;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.Owner = GetOwner();
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    
    AActor* NewActor = GetWorld()->SpawnActor<AActor>(PooledObjectClass, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
    
    if (NewActor)
    {
        InitializePooledObject(NewActor);
    }
    
    return NewActor;
}

void UObjectPoolComponent::InitializePooledObject(AActor* Object)
{
    if (!IsValid(Object))
    {
        return;
    }

    // 초기 상태로 설정 (비활성화)
    Object->SetActorHiddenInGame(true);
    Object->SetActorEnableCollision(false);
    Object->SetActorTickEnabled(false);
    
    // 루트 컴포넌트가 있으면 물리 비활성화
    if (UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(Object->GetRootComponent()))
    {
        RootPrimitive->SetSimulatePhysics(false);
        RootPrimitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}

void UObjectPoolComponent::ResetPooledObject(AActor* Object)
{
    if (!IsValid(Object))
    {
        return;
    }

    // 오브젝트를 비활성 상태로 리셋
    Object->SetActorHiddenInGame(true);
    Object->SetActorEnableCollision(false);
    Object->SetActorTickEnabled(false);
    Object->SetActorLocation(FVector::ZeroVector);
    Object->SetActorRotation(FRotator::ZeroRotator);
    
    // 물리 상태 리셋
    if (UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(Object->GetRootComponent()))
    {
        RootPrimitive->SetSimulatePhysics(false);
        RootPrimitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        RootPrimitive->SetPhysicsLinearVelocity(FVector::ZeroVector);
        RootPrimitive->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    }
}

void UObjectPoolComponent::CheckAutoReturn()
{
    // 역순으로 체크 (배열 수정 중 안전성)
    for (int32 i = ActiveObjects.Num() - 1; i >= 0; --i)
    {
        AActor* ActiveObject = ActiveObjects[i];
        
        if (!IsValid(ActiveObject))
        {
            ActiveObjects.RemoveAt(i);
            continue;
        }
        
        // IPoolableObject 인터페이스로 수명 체크
        if (ActiveObject->Implements<UPoolableObject>())
        {
            if (IPoolableObject::Execute_ShouldReturnToPool(ActiveObject))
            {
                ReturnObject(ActiveObject);
            }
        }
    }
}

bool UObjectPoolComponent::ValidatePool() const
{
    // 디버그용 풀 무결성 검증
    bool bIsValid = true;
    
    // 중복 오브젝트 체크
    TSet<AActor*> UniqueObjects;
    for (AActor* PooledObject : PooledObjects)
    {
        if (UniqueObjects.Contains(PooledObject))
        {
            UE_LOG(LogTemp, Error, TEXT("ObjectPool: 풀에 중복된 오브젝트 발견"));
            bIsValid = false;
        }
        UniqueObjects.Add(PooledObject);
    }
    
    for (AActor* ActiveObject : ActiveObjects)
    {
        if (UniqueObjects.Contains(ActiveObject))
        {
            UE_LOG(LogTemp, Error, TEXT("ObjectPool: 활성 목록에 중복된 오브젝트 발견"));
            bIsValid = false;
        }
        UniqueObjects.Add(ActiveObject);
    }
    
    return bIsValid;
}