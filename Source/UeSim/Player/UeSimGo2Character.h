#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "UeSimGo2Character.generated.h"

class UCameraComponent;
class UGo2EpisodeRecorderComponent;
class UInputAction;
class UInputMappingContext;
class USceneComponent;
class USpringArmComponent;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EGo2CameraDirection : uint8
{
	Front,
	Rear,
	Left,
	Right
};

UENUM(BlueprintType)
enum class EGo2ViewMode : uint8
{
	FirstPerson,
	ThirdPerson
};

UCLASS()
class UESIM_API AUeSimGo2Character : public ACharacter
{
	GENERATED_BODY()

public:
	AUeSimGo2Character();

	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PawnClientRestart() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UFUNCTION(BlueprintCallable, Category = "Go2|Camera")
	void SetActiveCamera(EGo2CameraDirection Direction);

	UFUNCTION(BlueprintCallable, Category = "Go2|Camera")
	void SetViewMode(EGo2ViewMode ViewMode);

	UFUNCTION(BlueprintCallable, Category = "Go2|Camera")
	void ToggleViewMode();

	UFUNCTION(BlueprintPure, Category = "Go2|Camera")
	UCameraComponent* GetActiveCameraComponent() const;

	UFUNCTION(BlueprintCallable, Category = "Go2|Camera")
	void SetCameraFov(EGo2CameraDirection Direction, float NewFov);

	UFUNCTION(BlueprintPure, Category = "Go2|Camera")
	UCameraComponent* GetFrontCamera() const;

	UFUNCTION(BlueprintPure, Category = "Go2|Camera")
	UCameraComponent* GetRearCamera() const;

	UFUNCTION(BlueprintPure, Category = "Go2|Camera")
	UCameraComponent* GetLeftCamera() const;

	UFUNCTION(BlueprintPure, Category = "Go2|Camera")
	UCameraComponent* GetRightCamera() const;

	UFUNCTION(BlueprintPure, Category = "Go2|Camera")
	EGo2ViewMode GetViewMode() const;

	UFUNCTION(BlueprintCallable, Category = "Go2|Recording")
	bool StartEpisodeRecording(const FString& SceneDescription = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Go2|Recording")
	void StopEpisodeRecording();

	UFUNCTION(BlueprintPure, Category = "Go2|Recording")
	bool IsEpisodeRecording() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2")
	TObjectPtr<UStaticMeshComponent> Go2BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Recording")
	TObjectPtr<UGo2EpisodeRecorderComponent> EpisodeRecorder;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USceneComponent> CameraPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USceneComponent> FrontCameraMount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USceneComponent> FrontCameraPitchPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<UCameraComponent> FrontCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USceneComponent> RearCameraMount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USceneComponent> RearCameraPitchPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<UCameraComponent> RearCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USceneComponent> LeftCameraMount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USceneComponent> LeftCameraPitchPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<UCameraComponent> LeftCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USceneComponent> RightCameraMount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USceneComponent> RightCameraPitchPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<UCameraComponent> RightCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<USpringArmComponent> ThirdPersonBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	TObjectPtr<UCameraComponent> ThirdPersonCamera;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Movement", meta = (ClampMin = "0.0"))
	float WalkSpeed = 280.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Movement", meta = (ClampMin = "0.0"))
	float JumpZVelocity = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Movement", meta = (ClampMin = "0.0"))
	float TurnRateDegrees = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera", meta = (ClampMin = "-89.0", ClampMax = "89.0"))
	float MinPitch = -55.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera", meta = (ClampMin = "-89.0", ClampMax = "89.0"))
	float MaxPitch = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera", meta = (ClampMin = "0.01"))
	float LookPitchRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Layout")
	bool bAutoFitFromMesh = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Layout")
	TObjectPtr<UStaticMesh> BodyMeshAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Layout")
	float MeshYawOffsetDegrees = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera", meta = (ClampMin = "5.0", ClampMax = "170.0"))
	float FrontCameraFov = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera", meta = (ClampMin = "5.0", ClampMax = "170.0"))
	float RearCameraFov = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera", meta = (ClampMin = "5.0", ClampMax = "170.0"))
	float LeftCameraFov = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera", meta = (ClampMin = "5.0", ClampMax = "170.0"))
	float RightCameraFov = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera", meta = (ClampMin = "5.0", ClampMax = "170.0"))
	float ThirdPersonCameraFov = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera", meta = (ClampMin = "50.0"))
	float ThirdPersonArmLength = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	EGo2ViewMode DefaultViewMode = EGo2ViewMode::FirstPerson;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	EGo2ViewMode ActiveViewMode = EGo2ViewMode::FirstPerson;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	EGo2CameraDirection DefaultCameraDirection = EGo2CameraDirection::Front;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Go2|Camera")
	EGo2CameraDirection ActiveCameraDirection = EGo2CameraDirection::Front;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> MoveForwardAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> MoveBackwardAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> MoveLeftAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> MoveRightAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> LookPitchAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> TurnLeftAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> TurnRightAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> FrontCameraAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> RearCameraAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> LeftCameraAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> RightCameraAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Go2|Input")
	TObjectPtr<UInputAction> TogglePerspectiveAction;

	float CurrentPitch = 0.0f;

	void HandleMoveForward(const FInputActionValue& Value);
	void HandleMoveBackward(const FInputActionValue& Value);
	void HandleMoveLeft(const FInputActionValue& Value);
	void HandleMoveRight(const FInputActionValue& Value);
	void HandleLookPitch(const FInputActionValue& Value);
	void HandleTurnLeft(const FInputActionValue& Value);
	void HandleTurnRight(const FInputActionValue& Value);
	void HandleJumpStarted(const FInputActionValue& Value);
	void HandleJumpCompleted(const FInputActionValue& Value);
	void HandleSelectFrontCamera(const FInputActionValue& Value);
	void HandleSelectRearCamera(const FInputActionValue& Value);
	void HandleSelectLeftCamera(const FInputActionValue& Value);
	void HandleSelectRightCamera(const FInputActionValue& Value);
	void HandleTogglePerspective(const FInputActionValue& Value);

private:
	void ApplyKeyboardMovementFallback();
	void AddDefaultInputMappingContext();
	void ApplyBodyMeshAsset();
	void ApplyMovementSettings();
	void ApplyCameraSettings();
	void ApplyAutoFitFromMesh();
	void ApplyMeshOrientation();
	UCameraComponent* GetCameraByDirection(EGo2CameraDirection Direction) const;
	float* GetFovPropertyByDirection(EGo2CameraDirection Direction);
};
