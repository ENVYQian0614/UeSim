#include "UeSimGo2Character.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Engine/StaticMesh.h"
#include "Recording/Go2EpisodeRecorderComponent.h"

AUeSimGo2Character::AUeSimGo2Character()
{
	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	GetCharacterMovement()->AirControl = 0.35f;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 28.0f);

	MeshYawOffsetDegrees = 0.0f;

	GetMesh()->SetVisibility(false);
	GetMesh()->SetHiddenInGame(true);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Go2BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Go2BodyMesh"));
	Go2BodyMesh->SetupAttachment(GetRootComponent());
	Go2BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Go2BodyMesh->SetGenerateOverlapEvents(false);
	Go2BodyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -28.0f));
	Go2BodyMesh->SetRelativeRotation(FRotator::ZeroRotator);
	Go2BodyMesh->SetRelativeScale3D(FVector(1.0f));

	EpisodeRecorder = CreateDefaultSubobject<UGo2EpisodeRecorderComponent>(TEXT("EpisodeRecorder"));

	CameraPivot = CreateDefaultSubobject<USceneComponent>(TEXT("CameraPivot"));
	CameraPivot->SetupAttachment(GetRootComponent());
	CameraPivot->SetRelativeLocation(FVector(0.0f, 0.0f, 18.0f));

	FrontCameraMount = CreateDefaultSubobject<USceneComponent>(TEXT("FrontCameraMount"));
	FrontCameraMount->SetupAttachment(CameraPivot);
	FrontCameraMount->SetRelativeRotation(FRotator::ZeroRotator);

	FrontCameraPitchPivot = CreateDefaultSubobject<USceneComponent>(TEXT("FrontCameraPitchPivot"));
	FrontCameraPitchPivot->SetupAttachment(FrontCameraMount);

	FrontCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FrontCamera"));
	FrontCamera->SetupAttachment(FrontCameraPitchPivot);
	FrontCamera->SetRelativeLocation(FVector::ZeroVector);
	FrontCamera->SetRelativeRotation(FRotator::ZeroRotator);
	FrontCamera->bUsePawnControlRotation = false;

	RearCameraMount = CreateDefaultSubobject<USceneComponent>(TEXT("RearCameraMount"));
	RearCameraMount->SetupAttachment(CameraPivot);
	RearCameraMount->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));

	RearCameraPitchPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RearCameraPitchPivot"));
	RearCameraPitchPivot->SetupAttachment(RearCameraMount);

	RearCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("RearCamera"));
	RearCamera->SetupAttachment(RearCameraPitchPivot);
	RearCamera->SetRelativeLocation(FVector::ZeroVector);
	RearCamera->SetRelativeRotation(FRotator::ZeroRotator);
	RearCamera->bUsePawnControlRotation = false;

	LeftCameraMount = CreateDefaultSubobject<USceneComponent>(TEXT("LeftCameraMount"));
	LeftCameraMount->SetupAttachment(CameraPivot);
	LeftCameraMount->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));

	LeftCameraPitchPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeftCameraPitchPivot"));
	LeftCameraPitchPivot->SetupAttachment(LeftCameraMount);

	LeftCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("LeftCamera"));
	LeftCamera->SetupAttachment(LeftCameraPitchPivot);
	LeftCamera->SetRelativeLocation(FVector::ZeroVector);
	LeftCamera->SetRelativeRotation(FRotator::ZeroRotator);
	LeftCamera->bUsePawnControlRotation = false;

	RightCameraMount = CreateDefaultSubobject<USceneComponent>(TEXT("RightCameraMount"));
	RightCameraMount->SetupAttachment(CameraPivot);
	RightCameraMount->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));

	RightCameraPitchPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RightCameraPitchPivot"));
	RightCameraPitchPivot->SetupAttachment(RightCameraMount);

	RightCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("RightCamera"));
	RightCamera->SetupAttachment(RightCameraPitchPivot);
	RightCamera->SetRelativeLocation(FVector::ZeroVector);
	RightCamera->SetRelativeRotation(FRotator::ZeroRotator);
	RightCamera->bUsePawnControlRotation = false;

	ThirdPersonBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("ThirdPersonBoom"));
	ThirdPersonBoom->SetupAttachment(GetRootComponent());
	ThirdPersonBoom->SetUsingAbsoluteRotation(false);
	ThirdPersonBoom->bUsePawnControlRotation = false;
	ThirdPersonBoom->bInheritPitch = false;
	ThirdPersonBoom->bInheritYaw = true;
	ThirdPersonBoom->bInheritRoll = false;
	ThirdPersonBoom->bDoCollisionTest = false;
	ThirdPersonBoom->TargetArmLength = ThirdPersonArmLength;
	ThirdPersonBoom->SetRelativeLocation(FVector(0.0f, 0.0f, 28.0f));
	ThirdPersonBoom->SetRelativeRotation(FRotator(-12.0f, 0.0f, 0.0f));

	ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));
	ThirdPersonCamera->SetupAttachment(ThirdPersonBoom, USpringArmComponent::SocketName);
	ThirdPersonCamera->bUsePawnControlRotation = false;

	ApplyBodyMeshAsset();
	ApplyMovementSettings();
	ApplyMeshOrientation();
	ApplyAutoFitFromMesh();
	ApplyCameraSettings();
}

void AUeSimGo2Character::BeginPlay()
{
	Super::BeginPlay();

	ApplyBodyMeshAsset();
	ApplyMovementSettings();
	ApplyMeshOrientation();
	ApplyAutoFitFromMesh();
	ApplyCameraSettings();
	AddDefaultInputMappingContext();
}

void AUeSimGo2Character::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	ApplyBodyMeshAsset();
	ApplyMovementSettings();
	ApplyMeshOrientation();
	ApplyAutoFitFromMesh();
	ApplyCameraSettings();
}

void AUeSimGo2Character::PawnClientRestart()
{
	Super::PawnClientRestart();

	AddDefaultInputMappingContext();
}

void AUeSimGo2Character::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ApplyKeyboardMovementFallback();
}

void AUeSimGo2Character::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInputComponent)
	{
		return;
	}

	if (MoveForwardAction)
	{
		EnhancedInputComponent->BindAction(MoveForwardAction, ETriggerEvent::Triggered, this, &AUeSimGo2Character::HandleMoveForward);
	}
	if (MoveBackwardAction)
	{
		EnhancedInputComponent->BindAction(MoveBackwardAction, ETriggerEvent::Triggered, this, &AUeSimGo2Character::HandleMoveBackward);
	}
	if (MoveLeftAction)
	{
		EnhancedInputComponent->BindAction(MoveLeftAction, ETriggerEvent::Triggered, this, &AUeSimGo2Character::HandleMoveLeft);
	}
	if (MoveRightAction)
	{
		EnhancedInputComponent->BindAction(MoveRightAction, ETriggerEvent::Triggered, this, &AUeSimGo2Character::HandleMoveRight);
	}
	if (LookPitchAction)
	{
		EnhancedInputComponent->BindAction(LookPitchAction, ETriggerEvent::Triggered, this, &AUeSimGo2Character::HandleLookPitch);
	}
	if (TurnLeftAction)
	{
		EnhancedInputComponent->BindAction(TurnLeftAction, ETriggerEvent::Triggered, this, &AUeSimGo2Character::HandleTurnLeft);
	}
	if (TurnRightAction)
	{
		EnhancedInputComponent->BindAction(TurnRightAction, ETriggerEvent::Triggered, this, &AUeSimGo2Character::HandleTurnRight);
	}
	if (JumpAction)
	{
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AUeSimGo2Character::HandleJumpStarted);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AUeSimGo2Character::HandleJumpCompleted);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Canceled, this, &AUeSimGo2Character::HandleJumpCompleted);
	}
	if (FrontCameraAction)
	{
		EnhancedInputComponent->BindAction(FrontCameraAction, ETriggerEvent::Started, this, &AUeSimGo2Character::HandleSelectFrontCamera);
	}
	if (RearCameraAction)
	{
		EnhancedInputComponent->BindAction(RearCameraAction, ETriggerEvent::Started, this, &AUeSimGo2Character::HandleSelectRearCamera);
	}
	if (LeftCameraAction)
	{
		EnhancedInputComponent->BindAction(LeftCameraAction, ETriggerEvent::Started, this, &AUeSimGo2Character::HandleSelectLeftCamera);
	}
	if (RightCameraAction)
	{
		EnhancedInputComponent->BindAction(RightCameraAction, ETriggerEvent::Started, this, &AUeSimGo2Character::HandleSelectRightCamera);
	}
	if (TogglePerspectiveAction)
	{
		EnhancedInputComponent->BindAction(TogglePerspectiveAction, ETriggerEvent::Started, this, &AUeSimGo2Character::HandleTogglePerspective);
	}
}

void AUeSimGo2Character::SetActiveCamera(EGo2CameraDirection Direction)
{
	ActiveCameraDirection = Direction;
	ActiveViewMode = EGo2ViewMode::FirstPerson;

	SetViewMode(EGo2ViewMode::FirstPerson);
}

void AUeSimGo2Character::SetViewMode(EGo2ViewMode ViewMode)
{
	ActiveViewMode = ViewMode;

	TArray<UCameraComponent*> Cameras = {FrontCamera, RearCamera, LeftCamera, RightCamera, ThirdPersonCamera};
	for (UCameraComponent* Camera : Cameras)
	{
		if (Camera)
		{
			Camera->SetActive(false);
		}
	}

	if (ViewMode == EGo2ViewMode::ThirdPerson)
	{
		if (ThirdPersonCamera)
		{
			ThirdPersonCamera->SetActive(true);
		}
		return;
	}

	if (UCameraComponent* ActiveCamera = GetCameraByDirection(ActiveCameraDirection))
	{
		ActiveCamera->SetActive(true);
	}
}

void AUeSimGo2Character::ToggleViewMode()
{
	const EGo2ViewMode NewViewMode = ActiveViewMode == EGo2ViewMode::FirstPerson
		? EGo2ViewMode::ThirdPerson
		: EGo2ViewMode::FirstPerson;
	SetViewMode(NewViewMode);
}

UCameraComponent* AUeSimGo2Character::GetActiveCameraComponent() const
{
	if (ActiveViewMode == EGo2ViewMode::ThirdPerson)
	{
		return ThirdPersonCamera;
	}
	return GetCameraByDirection(ActiveCameraDirection);
}

void AUeSimGo2Character::SetCameraFov(EGo2CameraDirection Direction, float NewFov)
{
	const float ClampedFov = FMath::Clamp(NewFov, 5.0f, 170.0f);

	if (float* FovProperty = GetFovPropertyByDirection(Direction))
	{
		*FovProperty = ClampedFov;
	}

	if (UCameraComponent* Camera = GetCameraByDirection(Direction))
	{
		Camera->SetFieldOfView(ClampedFov);
	}
}

UCameraComponent* AUeSimGo2Character::GetFrontCamera() const
{
	return FrontCamera;
}

UCameraComponent* AUeSimGo2Character::GetRearCamera() const
{
	return RearCamera;
}

UCameraComponent* AUeSimGo2Character::GetLeftCamera() const
{
	return LeftCamera;
}

UCameraComponent* AUeSimGo2Character::GetRightCamera() const
{
	return RightCamera;
}

EGo2ViewMode AUeSimGo2Character::GetViewMode() const
{
	return ActiveViewMode;
}

bool AUeSimGo2Character::StartEpisodeRecording(const FString& SceneDescription)
{
	return EpisodeRecorder ? EpisodeRecorder->StartRecording(SceneDescription) : false;
}

void AUeSimGo2Character::StopEpisodeRecording()
{
	if (EpisodeRecorder)
	{
		EpisodeRecorder->StopRecording();
	}
}

bool AUeSimGo2Character::IsEpisodeRecording() const
{
	return EpisodeRecorder && EpisodeRecorder->IsRecording();
}

void AUeSimGo2Character::HandleMoveForward(const FInputActionValue& Value)
{
	if (!Value.Get<bool>())
	{
		return;
	}

	AddMovementInput(GetActorForwardVector(), 1.0f);
}

void AUeSimGo2Character::HandleMoveBackward(const FInputActionValue& Value)
{
	if (!Value.Get<bool>())
	{
		return;
	}

	AddMovementInput(GetActorForwardVector(), -1.0f);
}

void AUeSimGo2Character::HandleMoveLeft(const FInputActionValue& Value)
{
	if (!Value.Get<bool>())
	{
		return;
	}

	AddMovementInput(GetActorRightVector(), -1.0f);
}

void AUeSimGo2Character::HandleMoveRight(const FInputActionValue& Value)
{
	if (!Value.Get<bool>())
	{
		return;
	}

	AddMovementInput(GetActorRightVector(), 1.0f);
}

void AUeSimGo2Character::HandleLookPitch(const FInputActionValue& Value)
{
	const float InputValue = Value.Get<float>();
	if (FMath::IsNearlyZero(InputValue))
	{
		return;
	}

	CurrentPitch = FMath::Clamp(CurrentPitch + InputValue * LookPitchRate, MinPitch, MaxPitch);
	FrontCameraPitchPivot->SetRelativeRotation(FRotator(CurrentPitch, 0.0f, 0.0f));
	RearCameraPitchPivot->SetRelativeRotation(FRotator(CurrentPitch, 0.0f, 0.0f));
	LeftCameraPitchPivot->SetRelativeRotation(FRotator(CurrentPitch, 0.0f, 0.0f));
	RightCameraPitchPivot->SetRelativeRotation(FRotator(CurrentPitch, 0.0f, 0.0f));
}

void AUeSimGo2Character::HandleTurnLeft(const FInputActionValue& Value)
{
	if (!Value.Get<bool>())
	{
		return;
	}

	const float DeltaYaw = -TurnRateDegrees * GetWorld()->GetDeltaSeconds();
	AddActorLocalRotation(FRotator(0.0f, DeltaYaw, 0.0f));
}

void AUeSimGo2Character::HandleTurnRight(const FInputActionValue& Value)
{
	if (!Value.Get<bool>())
	{
		return;
	}

	const float DeltaYaw = TurnRateDegrees * GetWorld()->GetDeltaSeconds();
	AddActorLocalRotation(FRotator(0.0f, DeltaYaw, 0.0f));
}

void AUeSimGo2Character::HandleJumpStarted(const FInputActionValue& Value)
{
	if (Value.Get<bool>())
	{
		Jump();
	}
}

void AUeSimGo2Character::HandleJumpCompleted(const FInputActionValue& Value)
{
	StopJumping();
}

void AUeSimGo2Character::HandleSelectFrontCamera(const FInputActionValue& Value)
{
	if (Value.Get<bool>())
	{
		SetActiveCamera(EGo2CameraDirection::Front);
	}
}

void AUeSimGo2Character::HandleSelectRearCamera(const FInputActionValue& Value)
{
	if (Value.Get<bool>())
	{
		SetActiveCamera(EGo2CameraDirection::Rear);
	}
}

void AUeSimGo2Character::HandleSelectLeftCamera(const FInputActionValue& Value)
{
	if (Value.Get<bool>())
	{
		SetActiveCamera(EGo2CameraDirection::Left);
	}
}

void AUeSimGo2Character::HandleSelectRightCamera(const FInputActionValue& Value)
{
	if (Value.Get<bool>())
	{
		SetActiveCamera(EGo2CameraDirection::Right);
	}
}

void AUeSimGo2Character::HandleTogglePerspective(const FInputActionValue& Value)
{
	if (Value.Get<bool>())
	{
		ToggleViewMode();
	}
}

void AUeSimGo2Character::ApplyKeyboardMovementFallback()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	const bool bHasDiscreteMoveActions = MoveForwardAction || MoveBackwardAction || MoveLeftAction || MoveRightAction;
	if (bHasDiscreteMoveActions)
	{
		return;
	}

	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController)
	{
		return;
	}

	float ForwardScale = 0.0f;
	float RightScale = 0.0f;

	if (PlayerController->IsInputKeyDown(EKeys::W))
	{
		ForwardScale += 1.0f;
	}
	if (PlayerController->IsInputKeyDown(EKeys::S))
	{
		ForwardScale -= 1.0f;
	}
	if (PlayerController->IsInputKeyDown(EKeys::D))
	{
		RightScale += 1.0f;
	}
	if (PlayerController->IsInputKeyDown(EKeys::A))
	{
		RightScale -= 1.0f;
	}

	if (!FMath::IsNearlyZero(ForwardScale))
	{
		AddMovementInput(GetActorForwardVector(), ForwardScale);
	}
	if (!FMath::IsNearlyZero(RightScale))
	{
		AddMovementInput(GetActorRightVector(), RightScale);
	}
}

void AUeSimGo2Character::AddDefaultInputMappingContext()
{
	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController)
	{
		return;
	}

	ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer();
	if (!LocalPlayer)
	{
		return;
	}

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if (!InputSubsystem)
	{
		return;
	}

	if (DefaultMappingContext)
	{
		InputSubsystem->RemoveMappingContext(DefaultMappingContext);
		InputSubsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void AUeSimGo2Character::ApplyBodyMeshAsset()
{
	if (Go2BodyMesh && BodyMeshAsset && Go2BodyMesh->GetStaticMesh() != BodyMeshAsset)
	{
		Go2BodyMesh->SetStaticMesh(BodyMeshAsset);
	}
}

void AUeSimGo2Character::ApplyMovementSettings()
{
	UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	MovementComponent->MaxWalkSpeed = WalkSpeed;
	MovementComponent->JumpZVelocity = JumpZVelocity;
}

void AUeSimGo2Character::ApplyMeshOrientation()
{
	Go2BodyMesh->SetRelativeRotation(FRotator(0.0f, MeshYawOffsetDegrees, 0.0f));
}

void AUeSimGo2Character::ApplyAutoFitFromMesh()
{
	if (!bAutoFitFromMesh)
	{
		return;
	}

	const UStaticMesh* StaticMesh = Go2BodyMesh ? Go2BodyMesh->GetStaticMesh() : nullptr;
	if (!StaticMesh)
	{
		return;
	}

	const FBoxSphereBounds MeshBounds = StaticMesh->GetBounds();
	const FVector Extents = MeshBounds.BoxExtent;
	const FVector Origin = MeshBounds.Origin;

	const float CapsuleRadius = FMath::Clamp(Extents.Y * 0.9f, 18.0f, 45.0f);
	const float CapsuleHalfHeight = FMath::Max(FMath::Clamp(Extents.Z + 10.0f, 24.0f, 70.0f), CapsuleRadius + 1.0f);
	GetCapsuleComponent()->SetCapsuleSize(CapsuleRadius, CapsuleHalfHeight);

	const float MeshBottom = Origin.Z - Extents.Z;
	Go2BodyMesh->SetRelativeLocation(FVector(-Origin.X, -Origin.Y, -CapsuleHalfHeight - MeshBottom));

	const float PivotHeight = FMath::Clamp(Extents.Z * 0.55f, 10.0f, 32.0f);
	const float FrontHeadForwardOffset = FMath::Clamp(Extents.X + 8.0f, 26.0f, 80.0f);
	const float FrontHeadHeightOffset = FMath::Clamp(Extents.Z * 0.30f, 8.0f, 20.0f);
	const float RearTailBackwardOffset = FMath::Clamp(Extents.X + 6.0f, 24.0f, 80.0f);
	const float RearTailHeightOffset = FMath::Clamp(Extents.Z * 0.18f, 4.0f, 14.0f);
	const float SideCameraHeightOffset = FMath::Clamp(Extents.Z * 0.22f, 4.0f, 16.0f);
	const float SideOffset = FMath::Clamp(Extents.Y * 0.9f, 10.0f, 32.0f);

	CameraPivot->SetRelativeLocation(FVector(0.0f, 0.0f, PivotHeight));
	// Keep the front camera slightly ahead of the mesh bounds so the dog's head
	// does not intrude into the first-person view.
	FrontCameraMount->SetRelativeLocation(FVector(FrontHeadForwardOffset, 0.0f, FrontHeadHeightOffset));
	RearCameraMount->SetRelativeLocation(FVector(-RearTailBackwardOffset, 0.0f, RearTailHeightOffset));
	LeftCameraMount->SetRelativeLocation(FVector(0.0f, -SideOffset, SideCameraHeightOffset));
	RightCameraMount->SetRelativeLocation(FVector(0.0f, SideOffset, SideCameraHeightOffset));

	ThirdPersonArmLength = FMath::Clamp(Extents.X * 2.8f, 120.0f, 280.0f);
	ThirdPersonBoom->TargetArmLength = ThirdPersonArmLength;
	ThirdPersonBoom->SetRelativeLocation(FVector(0.0f, 0.0f, PivotHeight));
	ThirdPersonBoom->SocketOffset = FVector(0.0f, 0.0f, Extents.Z * 0.35f);
}

void AUeSimGo2Character::ApplyCameraSettings()
{
	CurrentPitch = FMath::Clamp(CurrentPitch, MinPitch, MaxPitch);
	FrontCameraPitchPivot->SetRelativeRotation(FRotator(CurrentPitch, 0.0f, 0.0f));
	RearCameraPitchPivot->SetRelativeRotation(FRotator(CurrentPitch, 0.0f, 0.0f));
	LeftCameraPitchPivot->SetRelativeRotation(FRotator(CurrentPitch, 0.0f, 0.0f));
	RightCameraPitchPivot->SetRelativeRotation(FRotator(CurrentPitch, 0.0f, 0.0f));
	ThirdPersonBoom->SetRelativeRotation(FRotator(CurrentPitch, 0.0f, 0.0f));
	ThirdPersonBoom->TargetArmLength = ThirdPersonArmLength;

	SetCameraFov(EGo2CameraDirection::Front, FrontCameraFov);
	SetCameraFov(EGo2CameraDirection::Rear, RearCameraFov);
	SetCameraFov(EGo2CameraDirection::Left, LeftCameraFov);
	SetCameraFov(EGo2CameraDirection::Right, RightCameraFov);
	ThirdPersonCamera->SetFieldOfView(FMath::Clamp(ThirdPersonCameraFov, 5.0f, 170.0f));

	if (!HasActorBegunPlay())
	{
		ActiveCameraDirection = DefaultCameraDirection;
		ActiveViewMode = DefaultViewMode;
	}

	SetViewMode(ActiveViewMode);
}

UCameraComponent* AUeSimGo2Character::GetCameraByDirection(EGo2CameraDirection Direction) const
{
	switch (Direction)
	{
	case EGo2CameraDirection::Front:
		return FrontCamera;
	case EGo2CameraDirection::Rear:
		return RearCamera;
	case EGo2CameraDirection::Left:
		return LeftCamera;
	case EGo2CameraDirection::Right:
		return RightCamera;
	default:
		return FrontCamera;
	}
}

float* AUeSimGo2Character::GetFovPropertyByDirection(EGo2CameraDirection Direction)
{
	switch (Direction)
	{
	case EGo2CameraDirection::Front:
		return &FrontCameraFov;
	case EGo2CameraDirection::Rear:
		return &RearCameraFov;
	case EGo2CameraDirection::Left:
		return &LeftCameraFov;
	case EGo2CameraDirection::Right:
		return &RightCameraFov;
	default:
		return nullptr;
	}
}
