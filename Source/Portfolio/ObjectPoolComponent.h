#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ObjectPoolComponent.generated.h"

/**
 * 풀링 가능한 오브젝트가 구현해야 하는 인터페이스
 * 성능 최적화와 메모리 관리를 위한 표준 인터페이스
 */
UINTERFACE(MinimalAPI, Blueprintable)
class UPoolableObject : public UInterface
{
    GENERATED_BODY()
};

class PORTFOLIO_API IPoolableObject
{
    GENERATED_BODY()

public:
    // 오브젝트가 풀에서 활성화될 때 호출
    UFUNCTION(BlueprintImplementableEvent, Category = "Object Pool")
    void OnActivateFromPool();

    // 오브젝트가 풀로 반환될 때 호출
    UFUNCTION(BlueprintImplementableEvent, Category = "Object Pool")
    void OnReturnToPool();

    // 오브젝트의 수명이 다했는지 확인 (자동 반환을 위해)
    UFUNCTION(BlueprintImplementableEvent, Category = "Object Pool")
    bool ShouldReturnToPool() const;

protected:
    // C++ 구현을 위한 가상 함수들
    virtual void ActivateFromPool_Implementation() {}
    virtual void ReturnToPool_Implementation() {}
    virtual bool ShouldReturnToPool_Implementation() const { return false; }
};

/**
 * 풀 통계 정보를 담는 구조체
 */
USTRUCT(BlueprintType)
struct PORTFOLIO_API FPoolStats
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Pool Stats")
    int32 TotalObjects;

    UPROPERTY(BlueprintReadOnly, Category = "Pool Stats")
    int32 ActiveObjects;

    UPROPERTY(BlueprintReadOnly, Category = "Pool Stats")
    int32 PooledObjects;

    UPROPERTY(BlueprintReadOnly, Category = "Pool Stats")
    int32 TotalAllocations;

    UPROPERTY(BlueprintReadOnly, Category = "Pool Stats")
    float PoolUtilization; // 활용도 (0.0 ~ 1.0)

    FPoolStats()
    {
        TotalObjects = 0;
        ActiveObjects = 0;
        PooledObjects = 0;
        TotalAllocations = 0;
        PoolUtilization = 0.0f;
    }
};

/**
 * 오브젝트 풀링 시스템
 * 메모리 할당과 GC 압박을 줄이는 풀링 관리자
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PORTFOLIO_API UObjectPoolComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UObjectPoolComponent();

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // 오브젝트 풀 초기화
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    void InitializePool(TSubclassOf<AActor> ObjectClass, int32 InitialPoolSize = 10, int32 MaxPoolSize = 100);

    // 오브젝트 대여
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    AActor* RentObject(const FVector& SpawnLocation = FVector::ZeroVector, const FRotator& SpawnRotation = FRotator::ZeroRotator);

    // 오브젝트 반환
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    bool ReturnObject(AActor* Object);

    // 모든 활성 오브젝트 반환
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    void ReturnAllActiveObjects();

    // 풀 크기 조정 (런타임 최적화)
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    void ResizePool(int32 NewSize);

    // 풀 통계 정보 반환
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Object Pool")
    FPoolStats GetPoolStats() const;

    // 풀 프리워밍 (게임 시작 시 성능 최적화)
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    void PrewarmPool();

    // 메모리 최적화 (사용하지 않는 오브젝트 정리)
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    void OptimizeMemory();

    // 디버그 정보 출력
    UFUNCTION(BlueprintCallable, Category = "Object Pool")
    void PrintDebugInfo() const;

protected:
    // 풀링할 오브젝트 클래스
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Object Pool")
    TSubclassOf<AActor> PooledObjectClass;

    // 초기 풀 크기
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Object Pool", meta = (ClampMin = "1", ClampMax = "1000"))
    int32 InitialPoolSize;

    // 최대 풀 크기 (메모리 보호)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Object Pool", meta = (ClampMin = "1", ClampMax = "10000"))
    int32 MaxPoolSize;

    // 자동 반환 체크 여부
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Object Pool")
    bool bAutoReturnCheck;

    // 자동 반환 체크 간격 (초)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Object Pool", meta = (ClampMin = "0.1", ClampMax = "10.0"))
    float AutoReturnCheckInterval;

    // 디버그 모드
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Debug")
    bool bDebugMode;

    // 풀 컨테이너들
    UPROPERTY()
    TArray<AActor*> PooledObjects; // 사용 가능한 오브젝트들

    UPROPERTY()
    TArray<AActor*> ActiveObjects; // 현재 사용 중인 오브젝트들

    // 통계 정보
    int32 TotalAllocations;
    float LastAutoCheckTime;

private:
    // 새 오브젝트 생성 (풀이 부족할 때)
    AActor* CreateNewObject();

    // 오브젝트 초기화 (풀에서 생성 시)
    void InitializePooledObject(AActor* Object);

    // 오브젝트 리셋 (풀로 반환 시)
    void ResetPooledObject(AActor* Object);

    // 자동 반환 체크 (수명이 다한 오브젝트들 정리)
    void CheckAutoReturn();

    // 풀 검증 (디버그용)
    bool ValidatePool() const;

    // 메모리 통계 계산
    void UpdatePoolStats() const;
};