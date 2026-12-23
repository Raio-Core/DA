"""Data members of Unreal Engine base classes that DarkAge classes inherit.

MSVC reports C4458 ("declaration hides class member") when a local or a
parameter in a member function reuses the name of a data member, including a
private member of an engine base class (UWidget::Slot, AActor::Owner and
ABrush::Brush have all broken DarkAge builds). The checker cannot read the
engine's headers on a GitHub runner, so the members that matter are listed
here. Add a name when MSVC reports a new one.

UE_BASES maps an engine class to its engine parent, so a DarkAge class that
derives from UUserWidget also picks up UWidget's members.
"""

UE_MEMBERS = {
    'UWidget': (
        'Slot Visibility Cursor Clipping Navigation ToolTipText ToolTipWidget ToolTipTextDelegate '
        'ToolTipWidgetDelegate RenderTransform RenderTransformPivot RenderOpacity bIsEnabled bIsVolatile '
        'bOverride_Cursor FlowDirectionPreference DisplayLabel CategoryName AccessibleWidgetData PixelSnapping '
        'MyWidget MyGCWidget NativeBindings bIsVariable bCreatedByConstructionScript VisibilityDelegate '
        'bIsEnabledDelegate bHiddenInDesigner bExpandedInDesigner bLockedInDesigner DesignerFlags'),
    'UUserWidget': (
        'ColorAndOpacity ForegroundColor Padding Priority bIsFocusable WidgetTree DesiredFocusWidget '
        'InputComponent TickFrequency ActiveSequencePlayers StoppedSequencePlayers NamedSlotBindings '
        'AnimationCallbacks bStopAction ColorAndOpacityDelegate ForegroundColorDelegate OnVisibilityChanged '
        'bHasScriptImplementedTick bHasScriptImplementedPaint bCanEverTick bCanEverPaint Extensions'),
    'UPanelWidget': 'Slots bCanHaveMultipleChildren',
    'UTextBlock': 'Text TextDelegate Font StrikeBrush ShadowOffset ShadowColorAndOpacity MinDesiredWidth',
    'UImage': 'Brush BrushDelegate',
    'UButton': 'WidgetStyle BackgroundColor ClickMethod TouchMethod PressMethod IsFocusable OnClicked OnPressed OnReleased OnHovered OnUnhovered',
    'UBorder': 'Background ContentColorAndOpacity HorizontalAlignment VerticalAlignment BrushColor DesiredSizeScale',
    'AActor': (
        'Owner Instigator Tags Children RootComponent Layers InputComponent NetDormancy Role RemoteRole '
        'CustomTimeDilation PrimaryActorTick bHidden InitialLifeSpan NetUpdateFrequency MinNetUpdateFrequency '
        'NetCullDistanceSquared NetTag NetPriority ReplicatedMovement AttachmentReplication OwnedComponents '
        'InstanceComponents ParentComponent bReplicates bCanBeDamaged SpawnCollisionHandlingMethod '
        'OnTakeAnyDamage OnDestroyed OnActorBeginOverlap OnActorEndOverlap'),
    'ABrush': 'Brush BrushComponent BrushType BrushColor PolyFlags BrushBuilder bColored bSolidWhenSelected',
    'APawn': (
        'Controller PlayerState LastHitBy AutoPossessPlayer AutoPossessAI AIControllerClass BaseEyeHeight '
        'ControlInputVector LastControlInputVector PreviousController bUseControllerRotationYaw '
        'bUseControllerRotationPitch bUseControllerRotationRoll'),
    'ACharacter': (
        'Mesh CharacterMovement CapsuleComponent JumpKeyHoldTime JumpMaxCount JumpMaxHoldTime JumpCurrentCount '
        'JumpForceTimeRemaining CrouchedEyeHeight bPressedJump bIsCrouched ReplicatedBasedMovement '
        'BaseTranslationOffset BaseRotationOffset LandedDelegate MovementModeChangedDelegate OnReachedJumpApex '
        'MeshComponentName CharacterMovementComponentName CapsuleComponentName'),
    'AController': 'Pawn PlayerState Character ControlRotation StateName TransformComponent StartSpot bAttachToPawn',
    'APlayerController': (
        'Player AcknowledgedPawn MyHUD PlayerCameraManager PlayerCameraManagerClass PlayerInput CheatManager '
        'CheatClass NetConnection RotationInput HiddenActors HiddenPrimitiveComponents bShowMouseCursor '
        'bEnableClickEvents DefaultMouseCursor CurrentMouseCursor ClickEventKeys NetPlayerIndex SpectatorPawn'),
    'APlayerState': (
        'Score PlayerId CompressedPing PlayerNamePrivate bIsSpectator bOnlySpectator bIsABot bIsInactive '
        'bFromPreviousLevel StartTime EngineMessageClass SavedNetworkAddress UniqueId PawnPrivate SessionName'),
    'AGameModeBase': (
        'GameState GameSession GameSessionClass GameStateClass DefaultPawnClass HUDClass PlayerControllerClass '
        'PlayerStateClass SpectatorClass ReplaySpectatorPlayerControllerClass OptionsString DefaultPlayerName '
        'bUseSeamlessTravel bStartPlayersAsSpectators bPauseable'),
    'AGameStateBase': 'GameModeClass AuthorityGameMode SpectatorClass PlayerArray bReplicatedHasBegunPlay',
    'AHUD': (
        'PlayerOwner Canvas DebugCanvas bShowHUD bShowDebugInfo bShowHitBoxDebugInfo bShowOverlays '
        'PostRenderedActors DebugDisplay ToggledDebugCategories WhiteColor GreenColor RedColor'),
    'UActorComponent': (
        'PrimaryComponentTick ComponentTags AssetUserData OwnerPrivate WorldPrivate bAutoActivate bReplicates '
        'bIsActive bAutoRegister bWantsInitializeComponent bIsEditorOnly OnComponentActivated OnComponentDeactivated '
        'CreationMethod'),
    'USceneComponent': (
        'RelativeLocation RelativeRotation RelativeScale3D AttachParent AttachChildren AttachSocketName '
        'ClientAttachedChildren Mobility ComponentVelocity Bounds ComponentToWorld bAbsoluteLocation '
        'bAbsoluteRotation bAbsoluteScale bVisible bHiddenInGame DetailMode'),
    'UPrimitiveComponent': (
        'BodyInstance LDMaxDrawDistance CachedMaxDrawDistance MinDrawDistance TranslucencySortPriority '
        'OnComponentHit OnComponentBeginOverlap OnComponentEndOverlap OnClicked CustomDepthStencilValue '
        'LightingChannels MoveIgnoreActors MoveIgnoreComponents BoundsScale SceneProxy'),
    'UMovementComponent': 'UpdatedComponent UpdatedPrimitive Velocity PlaneConstraintNormal PlaneConstraintOrigin',
    'UCharacterMovementComponent': (
        'CharacterOwner MaxWalkSpeed MovementMode GravityScale JumpZVelocity MaxAcceleration BrakingFriction '
        'GroundFriction RotationRate bOrientRotationToMovement MaxWalkSpeedCrouched MaxSwimSpeed MaxFlySpeed'),
    'UGameplayAbility': (
        'CurrentActorInfo CurrentSpecHandle CurrentEventData InstancingPolicy NetExecutionPolicy '
        'CostGameplayEffectClass CooldownGameplayEffectClass ActivationOwnedTags ActivationRequiredTags '
        'ActivationBlockedTags CancelAbilitiesWithTag BlockAbilitiesWithTag AbilityTriggers ReplicationPolicy '
        'NetSecurityPolicy bIsActive bIsCancelable ActiveTasks'),
    'FAutomationTestBase': 'TestName TestParameterContext bComplexTask bRunOnSeparateThread bSuppressLogs ExecutionInfo ExpectedMessages',
}

UE_BASES = {
    'UUserWidget': 'UWidget', 'UPanelWidget': 'UWidget', 'UContentWidget': 'UPanelWidget',
    'UCanvasPanel': 'UPanelWidget', 'UVerticalBox': 'UPanelWidget', 'UHorizontalBox': 'UPanelWidget',
    'UScrollBox': 'UPanelWidget', 'UOverlay': 'UPanelWidget', 'UGridPanel': 'UPanelWidget',
    'UUniformGridPanel': 'UPanelWidget', 'UWrapBox': 'UPanelWidget', 'USizeBox': 'UContentWidget',
    'UBorder': 'UContentWidget', 'UButton': 'UContentWidget', 'UTextLayoutWidget': 'UWidget',
    'UTextBlock': 'UTextLayoutWidget', 'URichTextBlock': 'UTextLayoutWidget', 'UImage': 'UWidget',
    'UProgressBar': 'UWidget', 'UEditableTextBox': 'UWidget', 'UEditableText': 'UWidget',
    'APawn': 'AActor', 'ACharacter': 'APawn', 'ADefaultPawn': 'APawn', 'AInfo': 'AActor',
    'ABrush': 'AActor', 'AVolume': 'ABrush', 'ATriggerVolume': 'AVolume', 'APhysicsVolume': 'AVolume',
    'AController': 'AActor', 'APlayerController': 'AController', 'AAIController': 'AController',
    'AGameModeBase': 'AInfo', 'AGameMode': 'AGameModeBase', 'AGameStateBase': 'AInfo',
    'AGameState': 'AGameStateBase', 'APlayerState': 'AInfo', 'AHUD': 'AActor', 'ATriggerBase': 'AActor',
    'ATriggerBox': 'ATriggerBase', 'ATriggerSphere': 'ATriggerBase', 'AStaticMeshActor': 'AActor',
    'USceneComponent': 'UActorComponent', 'UPrimitiveComponent': 'USceneComponent',
    'UMeshComponent': 'UPrimitiveComponent', 'UStaticMeshComponent': 'UMeshComponent',
    'UInstancedStaticMeshComponent': 'UStaticMeshComponent',
    'UHierarchicalInstancedStaticMeshComponent': 'UInstancedStaticMeshComponent',
    'USkinnedMeshComponent': 'UMeshComponent', 'USkeletalMeshComponent': 'USkinnedMeshComponent',
    'UShapeComponent': 'UPrimitiveComponent', 'UCapsuleComponent': 'UShapeComponent',
    'USphereComponent': 'UShapeComponent', 'UBoxComponent': 'UShapeComponent',
    'UWidgetComponent': 'UMeshComponent', 'UTextRenderComponent': 'UPrimitiveComponent',
    'UDecalComponent': 'USceneComponent', 'ULightComponentBase': 'USceneComponent',
    'UAudioComponent': 'USceneComponent', 'USpringArmComponent': 'USceneComponent',
    'UCameraComponent': 'USceneComponent', 'UMovementComponent': 'UActorComponent',
    'UNavMovementComponent': 'UMovementComponent', 'UPawnMovementComponent': 'UNavMovementComponent',
    'UCharacterMovementComponent': 'UPawnMovementComponent',
    'UGameplayTasksComponent': 'UActorComponent', 'UAbilitySystemComponent': 'UGameplayTasksComponent',
}
