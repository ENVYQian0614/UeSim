import unreal


ROOT = "/Game/Go2"
BLUEPRINT_DIR = f"{ROOT}/Blueprints"
INPUT_DIR = f"{ROOT}/Input"
GO2_MESH_PATH = "/Game/Fab/Robot_dog_Unitree_Go2/robot_dog_unitree_go2/StaticMeshes/robot_dog_unitree_go2.robot_dog_unitree_go2"


def log(message: str) -> None:
    unreal.log(f"[CreateGo2Assets] {message}")


def warn(message: str) -> None:
    unreal.log_warning(f"[CreateGo2Assets] {message}")


def ensure_directory(path: str) -> None:
    if not unreal.EditorAssetLibrary.does_directory_exist(path):
        unreal.EditorAssetLibrary.make_directory(path)


def delete_asset_if_exists(asset_path: str) -> None:
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        if unreal.EditorAssetLibrary.delete_asset(asset_path):
            log(f"Deleted obsolete asset {asset_path}")
        else:
            warn(f"Failed to delete obsolete asset {asset_path}")


def create_or_load_blueprint(asset_name: str, package_path: str, parent_class) -> unreal.Object:
    asset_path = f"{package_path}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        asset = unreal.EditorAssetLibrary.load_asset(asset_path)
        log(f"Loaded existing blueprint {asset_path}")
        return asset

    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(asset_name, package_path, None, factory)
    if not blueprint:
        raise RuntimeError(f"Failed to create blueprint {asset_path}")

    log(f"Created blueprint {asset_path}")
    return blueprint


def create_or_load_data_asset(asset_name: str, package_path: str, asset_class) -> unreal.Object:
    asset_path = f"{package_path}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        asset = unreal.EditorAssetLibrary.load_asset(asset_path)
        log(f"Loaded existing asset {asset_path}")
        return asset

    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", asset_class)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(asset_name, package_path, asset_class, factory)
    if not asset:
        raise RuntimeError(f"Failed to create asset {asset_path}")

    log(f"Created asset {asset_path}")
    return asset


def save_asset(asset: unreal.Object) -> None:
    unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)


def make_key(key_name: str) -> unreal.Key:
    key = unreal.Key()
    try:
        key.import_text(key_name)
    except Exception:
        key.import_text(f"(KeyName=\"{key_name}\")")
    return key


def configure_input_action(asset: unreal.Object, value_type) -> None:
    asset.set_editor_property("value_type", value_type)
    save_asset(asset)

def set_blueprint_defaults(blueprint_path: str, **properties) -> None:
    generated_class = unreal.EditorAssetLibrary.load_blueprint_class(blueprint_path)
    if not generated_class:
        raise RuntimeError(f"Failed to load generated class for {blueprint_path}")

    cdo = unreal.get_default_object(generated_class)
    for property_name, property_value in properties.items():
        cdo.set_editor_property(property_name, property_value)

    unreal.EditorAssetLibrary.save_asset(blueprint_path, only_if_is_dirty=False)


def main() -> None:
    ensure_directory(ROOT)
    ensure_directory(BLUEPRINT_DIR)
    ensure_directory(INPUT_DIR)

    go2_character_class = unreal.load_class(None, "/Script/UeSim.UeSimGo2Character")
    go2_game_mode_class = unreal.load_class(None, "/Script/UeSim.UeSimGameMode")
    if not go2_character_class or not go2_game_mode_class:
        raise RuntimeError("Project classes are not available for asset creation.")

    bp_go2 = create_or_load_blueprint("BP_Go2Character", BLUEPRINT_DIR, go2_character_class)
    bp_game_mode = create_or_load_blueprint("BP_UeSimGameMode", BLUEPRINT_DIR, go2_game_mode_class)
    delete_asset_if_exists(f"{INPUT_DIR}/IA_Go2Move")

    go2_mesh = unreal.EditorAssetLibrary.load_asset(GO2_MESH_PATH)
    if not go2_mesh:
        raise RuntimeError(f"Failed to load Go2 mesh at {GO2_MESH_PATH}")

    ia_move_forward = create_or_load_data_asset("IA_Go2MoveForward", INPUT_DIR, unreal.InputAction)
    ia_move_backward = create_or_load_data_asset("IA_Go2MoveBackward", INPUT_DIR, unreal.InputAction)
    ia_move_left = create_or_load_data_asset("IA_Go2MoveLeft", INPUT_DIR, unreal.InputAction)
    ia_move_right = create_or_load_data_asset("IA_Go2MoveRight", INPUT_DIR, unreal.InputAction)
    ia_look_pitch = create_or_load_data_asset("IA_Go2LookPitch", INPUT_DIR, unreal.InputAction)
    ia_turn_left = create_or_load_data_asset("IA_Go2TurnLeft", INPUT_DIR, unreal.InputAction)
    ia_turn_right = create_or_load_data_asset("IA_Go2TurnRight", INPUT_DIR, unreal.InputAction)
    ia_jump = create_or_load_data_asset("IA_Go2Jump", INPUT_DIR, unreal.InputAction)
    ia_camera_front = create_or_load_data_asset("IA_Go2FrontCamera", INPUT_DIR, unreal.InputAction)
    ia_camera_rear = create_or_load_data_asset("IA_Go2RearCamera", INPUT_DIR, unreal.InputAction)
    ia_camera_left = create_or_load_data_asset("IA_Go2LeftCamera", INPUT_DIR, unreal.InputAction)
    ia_camera_right = create_or_load_data_asset("IA_Go2RightCamera", INPUT_DIR, unreal.InputAction)
    ia_toggle_perspective = create_or_load_data_asset("IA_Go2TogglePerspective", INPUT_DIR, unreal.InputAction)
    imc_go2 = create_or_load_data_asset("IMC_Go2", INPUT_DIR, unreal.InputMappingContext)

    configure_input_action(ia_move_forward, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_move_backward, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_move_left, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_move_right, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_look_pitch, unreal.InputActionValueType.AXIS1D)
    configure_input_action(ia_turn_left, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_turn_right, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_jump, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_camera_front, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_camera_rear, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_camera_left, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_camera_right, unreal.InputActionValueType.BOOLEAN)
    configure_input_action(ia_toggle_perspective, unreal.InputActionValueType.BOOLEAN)

    go2_blueprint_path = f"{BLUEPRINT_DIR}/BP_Go2Character"
    game_mode_blueprint_path = f"{BLUEPRINT_DIR}/BP_UeSimGameMode"
    go2_generated_class = unreal.EditorAssetLibrary.load_blueprint_class(go2_blueprint_path)
    if not go2_generated_class:
        raise RuntimeError("Failed to load BP_Go2Character generated class.")

    set_blueprint_defaults(
        go2_blueprint_path,
        body_mesh_asset=go2_mesh,
        mesh_yaw_offset_degrees=0.0,
        auto_fit_from_mesh=True,
        default_mapping_context=imc_go2,
        move_action=None,
        move_forward_action=ia_move_forward,
        move_backward_action=ia_move_backward,
        move_left_action=ia_move_left,
        move_right_action=ia_move_right,
        look_pitch_action=ia_look_pitch,
        turn_left_action=ia_turn_left,
        turn_right_action=ia_turn_right,
        jump_action=ia_jump,
        front_camera_action=ia_camera_front,
        rear_camera_action=ia_camera_rear,
        left_camera_action=ia_camera_left,
        right_camera_action=ia_camera_right,
        toggle_perspective_action=ia_toggle_perspective,
    )
    set_blueprint_defaults(
        game_mode_blueprint_path,
        default_pawn_class=go2_generated_class,
    )

    try:
        imc_go2.unmap_all()
        imc_go2.map_key(ia_move_forward, make_key("W"))
        imc_go2.map_key(ia_move_backward, make_key("S"))
        imc_go2.map_key(ia_move_left, make_key("A"))
        imc_go2.map_key(ia_move_right, make_key("D"))
        imc_go2.map_key(ia_look_pitch, make_key("MouseY"))
        imc_go2.map_key(ia_turn_left, make_key("Q"))
        imc_go2.map_key(ia_turn_right, make_key("E"))
        imc_go2.map_key(ia_jump, make_key("SpaceBar"))
        imc_go2.map_key(ia_camera_front, make_key("One"))
        imc_go2.map_key(ia_camera_rear, make_key("Two"))
        imc_go2.map_key(ia_camera_left, make_key("Three"))
        imc_go2.map_key(ia_camera_right, make_key("Four"))
        imc_go2.map_key(ia_toggle_perspective, make_key("Tab"))
    except Exception as error:
        warn(f"Failed to fully configure IMC_Go2 mappings: {error}")

    save_asset(imc_go2)
    save_asset(bp_go2)
    save_asset(bp_game_mode)
    log("Go2 assets created successfully")


if __name__ == "__main__":
    main()
