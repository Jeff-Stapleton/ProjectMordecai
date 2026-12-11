"""Idempotent Unreal Editor script to author and save all US-118 front-end content.

Creates / updates and saves:
  1. /Game/UI/B_LyraFrontendStateComponent (P2):
       MainScreenClass       = /Script/LyraGame.MordecaiTitleScreenWidget
       PressStartScreenClass = None (drops W_LyraStartup)
  2. /Game/System/FrontEnd/B_LyraFrontEnd_Experience (P2 / #61):
       Removes GameFeatureAction_SplitscreenConfig
  3. /MordecaiCore/System/Playlists/DA_Mordecai_MovementTest (P4, ExtraArgs={"bIsDevOnly": "true"})
     /MordecaiCore/System/Playlists/DA_Mordecai_CombatTest   (P4, ExtraArgs={"bIsDevOnly": "true"})
       (Leaves DA_Mordecai_Arena untouched.)
  4. /MordecaiCore/UI/TinTally/DT_MordecaiFrontEndActions (P6, FCommonInputActionDataBase)
  5. /MordecaiCore/UI/TinTally/DT_LoadingTips (P8, FMordecaiLoadingTipRow, 6 tips)
  6. /MordecaiCore/Environment/FrontEnd/M_FE_DioramaBase + MI_FE_* materials
     and /Game/System/FrontEnd/Maps/L_LyraFrontEnd (P1):
       Removes B_LoadRandomLobbyBackground and old Lyra planes/camera;
       builds a grey-box toy-island-in-a-display-case diorama framed on the right
       half (x >= 960) with calm dark velvet-slate left half (x = 0..940),
       warm museum lighting, locked exposure, and AMordecaiFrontEndBackdropCamera.

Runs INSIDE Unreal Editor via Scripts/ue_remote_exec.py (must not run during PIE).
"""

import json
import os
import unreal


def _log(msg):
    print(f"[US118Setup] {msg}")


def _make_primary_asset_id(type_name, asset_name):
    aid = unreal.PrimaryAssetId()
    try:
        atype = unreal.PrimaryAssetType(type_name)
    except Exception:
        atype = unreal.PrimaryAssetType()
        atype.set_editor_property("name", unreal.Name(type_name))
    aid.primary_asset_type = atype
    aid.primary_asset_name = unreal.Name(asset_name)
    return aid


def _save_and_check(asset_path):
    ok = unreal.EditorAssetLibrary.save_asset(asset_path, only_if_is_dirty=False)
    if not ok:
        raise RuntimeError(f"Failed to save asset: {asset_path}")
    _log(f"Saved {asset_path}")


def _update_frontend_state_component():
    bp_path = "/Game/UI/B_LyraFrontendStateComponent"
    bp = unreal.load_asset(bp_path)
    if not bp:
        raise RuntimeError(f"Could not load {bp_path}")
    bp_cls = unreal.EditorAssetLibrary.load_blueprint_class(bp_path)
    if not bp_cls:
        raise RuntimeError(f"Could not load blueprint class for {bp_path}")
    cdo = unreal.get_default_object(bp_cls)

    title_cls = unreal.MordecaiTitleScreenWidget.static_class()
    cdo.set_editor_property("main_screen_class", title_cls)
    cdo.set_editor_property("press_start_screen_class", None)

    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    _save_and_check(bp_path)

    # Verify readback
    bp_cls2 = unreal.EditorAssetLibrary.load_blueprint_class(bp_path)
    cdo2 = unreal.get_default_object(bp_cls2)
    main_got = cdo2.get_editor_property("main_screen_class")
    press_got = cdo2.get_editor_property("press_start_screen_class")
    _log(f"B_LyraFrontendStateComponent verified: main_screen_class={main_got}, press_start_screen_class={press_got}")
    if not main_got or "MordecaiTitleScreenWidget" not in str(main_got):
        raise RuntimeError(f"MainScreenClass did not persist: {main_got}")
    if press_got is not None and "W_LyraStartup" in str(press_got):
        raise RuntimeError(f"PressStartScreenClass still references W_LyraStartup: {press_got}")


def _update_frontend_experience():
    bp_path = "/Game/System/FrontEnd/B_LyraFrontEnd_Experience"
    bp = unreal.load_asset(bp_path)
    if not bp:
        raise RuntimeError(f"Could not load {bp_path}")
    bp_cls = unreal.EditorAssetLibrary.load_blueprint_class(bp_path)
    cdo = unreal.get_default_object(bp_cls)
    actions = list(cdo.get_editor_property("actions") or [])
    filtered = [a for a in actions if a and a.get_class().get_name() != "GameFeatureAction_SplitscreenConfig"]
    removed = len(actions) - len(filtered)
    cdo.set_editor_property("actions", filtered)

    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    _save_and_check(bp_path)

    bp_cls2 = unreal.EditorAssetLibrary.load_blueprint_class(bp_path)
    cdo2 = unreal.get_default_object(bp_cls2)
    after = list(cdo2.get_editor_property("actions") or [])
    if any(a and a.get_class().get_name() == "GameFeatureAction_SplitscreenConfig" for a in after):
        raise RuntimeError("GameFeatureAction_SplitscreenConfig still present after save!")
    _log(f"B_LyraFrontEnd_Experience verified: removed {removed} splitscreen action(s), {len(after)} remaining")


def _upsert_dev_playlist(asset_name, map_path, title, subtitle, description):
    folder = "/MordecaiCore/System/Playlists"
    full_path = f"{folder}/{asset_name}"
    asset = unreal.load_asset(full_path) if unreal.EditorAssetLibrary.does_asset_exist(full_path) else None
    if asset is None:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.LyraUserFacingExperienceDefinition.static_class())
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            asset_name, folder, unreal.LyraUserFacingExperienceDefinition, factory
        )
        if asset is None:
            raise RuntimeError(f"Failed to create playlist asset {full_path}")

    asset.set_editor_property("map_id", _make_primary_asset_id("Map", map_path))
    asset.set_editor_property(
        "experience_id",
        _make_primary_asset_id("LyraExperienceDefinition", "B_MordecaiArenaExperience"),
    )
    asset.set_editor_property("tile_title", unreal.Text(title))
    asset.set_editor_property("tile_sub_title", unreal.Text(subtitle))
    asset.set_editor_property("tile_description", unreal.Text(description))
    asset.set_editor_property("show_in_front_end", True)
    asset.set_editor_property("is_default_experience", False)
    asset.set_editor_property("extra_args", {"bIsDevOnly": "true"})

    _save_and_check(full_path)
    reloaded = unreal.load_asset(full_path)
    extra = dict(reloaded.get_editor_property("extra_args") or {})
    if extra.get("bIsDevOnly") != "true":
        raise RuntimeError(f"{full_path} ExtraArgs['bIsDevOnly'] did not persist: {extra}")
    _log(f"Playlist {full_path} verified (title={title!r}, map={map_path}, extra_args={extra})")


def _upsert_datatable(folder, asset_name, row_struct, rows_json_list):
    full_path = f"{folder}/{asset_name}"
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        unreal.EditorAssetLibrary.make_directory(folder)

    dt = unreal.load_asset(full_path) if unreal.EditorAssetLibrary.does_asset_exist(full_path) else None
    if dt is None:
        factory = unreal.DataTableFactory()
        factory.struct = row_struct
        dt = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            asset_name, folder, unreal.DataTable, factory
        )
        if dt is None:
            raise RuntimeError(f"Failed to create DataTable {full_path}")

    payload = json.dumps(rows_json_list)
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, payload)
    if not ok:
        raise RuntimeError(f"fill_data_table_from_json_string failed for {full_path}")

    _save_and_check(full_path)
    names = list(unreal.DataTableFunctionLibrary.get_data_table_row_names(dt))
    _log(f"DataTable {full_path} verified: {len(names)} rows -> {[str(n) for n in names]}")
    if len(names) != len(rows_json_list):
        raise RuntimeError(f"{full_path} expected {len(rows_json_list)} rows, got {len(names)}")


def _create_frontend_actions_datatable():
    rows = [
        {
            "Name": "FrontEnd_MoveVertical",
            "DisplayName": "Move",
            "HoldDisplayName": "",
            "NavBarPriority": 10,
            "KeyboardInputTypeInfo": {"Key": {"KeyName": "Up"}},
            "DefaultGamepadInputTypeInfo": {"Key": {"KeyName": "Gamepad_DPad_Up"}},
        },
        {
            "Name": "FrontEnd_MoveDown",
            "DisplayName": "Move",
            "HoldDisplayName": "",
            "NavBarPriority": 11,
            "KeyboardInputTypeInfo": {"Key": {"KeyName": "Down"}},
            "DefaultGamepadInputTypeInfo": {"Key": {"KeyName": "Gamepad_DPad_Down"}},
        },
        {
            "Name": "FrontEnd_MoveHorizontal",
            "DisplayName": "Move",
            "HoldDisplayName": "",
            "NavBarPriority": 10,
            "KeyboardInputTypeInfo": {"Key": {"KeyName": "Left"}},
            "DefaultGamepadInputTypeInfo": {"Key": {"KeyName": "Gamepad_DPad_Left"}},
        },
        {
            "Name": "FrontEnd_MoveRight",
            "DisplayName": "Move",
            "HoldDisplayName": "",
            "NavBarPriority": 11,
            "KeyboardInputTypeInfo": {"Key": {"KeyName": "Right"}},
            "DefaultGamepadInputTypeInfo": {"Key": {"KeyName": "Gamepad_DPad_Right"}},
        },
        {
            "Name": "FrontEnd_Select",
            "DisplayName": "Select",
            "HoldDisplayName": "",
            "NavBarPriority": 20,
            "KeyboardInputTypeInfo": {"Key": {"KeyName": "Enter"}},
            "DefaultGamepadInputTypeInfo": {"Key": {"KeyName": "Gamepad_FaceButton_Bottom"}},
        },
        {
            "Name": "FrontEnd_Start",
            "DisplayName": "Start",
            "HoldDisplayName": "",
            "NavBarPriority": 20,
            "KeyboardInputTypeInfo": {"Key": {"KeyName": "Enter"}},
            "DefaultGamepadInputTypeInfo": {"Key": {"KeyName": "Gamepad_FaceButton_Bottom"}},
        },
        {
            "Name": "FrontEnd_Back",
            "DisplayName": "Back",
            "HoldDisplayName": "",
            "NavBarPriority": 30,
            "KeyboardInputTypeInfo": {"Key": {"KeyName": "Escape"}},
            "DefaultGamepadInputTypeInfo": {"Key": {"KeyName": "Gamepad_FaceButton_Right"}},
        },
    ]
    _upsert_datatable(
        "/MordecaiCore/UI/TinTally",
        "DT_MordecaiFrontEndActions",
        unreal.CommonInputActionDataBase.static_struct(),
        rows,
    )


def _create_loading_tips_datatable():
    # Accurate Mordecai combat/controls tips aligned with Specs/control_bindings_v1.1.md (P8)
    rows = [
        {
            "Name": "Tip_Dodge",
            "KBMKey": {"KeyName": "SpaceBar"},
            "GamepadKey": {"KeyName": "Gamepad_FaceButton_Bottom"},
            "TipText": "Tap Space to dodge-roll through incoming attacks and recover position.",
        },
        {
            "Name": "Tip_Block",
            "KBMKey": {"KeyName": "RightMouseButton"},
            "GamepadKey": {"KeyName": "Gamepad_LeftTrigger"},
            "TipText": "Hold Right Click to raise your guard. A timed block deflects heavy blows.",
        },
        {
            "Name": "Tip_Inventory",
            "KBMKey": {"KeyName": "I"},
            "GamepadKey": {"KeyName": "Gamepad_Special_Left"},
            "TipText": "Open your pack to inspect relics and identify mysterious finds in town.",
        },
        {
            "Name": "Tip_Attack",
            "KBMKey": {"KeyName": "LeftMouseButton"},
            "GamepadKey": {"KeyName": "Gamepad_RightShoulder"},
            "TipText": "Chain light strikes to wear down enemy posture before delivering a stagger.",
        },
        {
            "Name": "Tip_Spell",
            "KBMKey": {"KeyName": "Q"},
            "GamepadKey": {"KeyName": "Gamepad_FaceButton_Left"},
            "TipText": "Cast prepared spells as your Spell Points recharge between exchanges.",
        },
        {
            "Name": "Tip_Sprint",
            "KBMKey": {"KeyName": "LeftShift"},
            "GamepadKey": {"KeyName": "Gamepad_LeftThumbstick"},
            "TipText": "Hold Sprint to cross the diorama quickly; leave stamina for a dodge.",
        },
    ]
    _upsert_datatable(
        "/MordecaiCore/UI/TinTally",
        "DT_LoadingTips",
        unreal.MordecaiLoadingTipRow.static_struct(),
        rows,
    )


def _ensure_diorama_materials():
    folder = "/MordecaiCore/Environment/FrontEnd"
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        unreal.EditorAssetLibrary.make_directory(folder)

    master_path = f"{folder}/M_FE_DioramaBase"
    mel = unreal.MaterialEditingLibrary
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

    master = unreal.load_asset(master_path) if unreal.EditorAssetLibrary.does_asset_exist(master_path) else None
    if master is None:
        mat_factory = unreal.MaterialFactoryNew()
        master = asset_tools.create_asset("M_FE_DioramaBase", folder, unreal.Material, mat_factory)
        if master is None:
            raise RuntimeError(f"Failed to create {master_path}")

    # Rebuild master node graph cleanly so it is always idempotent
    mel.delete_all_material_expressions(master)

    base_param = mel.create_material_expression(master, unreal.MaterialExpressionVectorParameter, -380, -140)
    base_param.set_editor_property("parameter_name", unreal.Name("BaseColor"))
    base_param.set_editor_property("default_value", unreal.LinearColor(0.18, 0.16, 0.15, 1.0))

    rough_param = mel.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -380, 60)
    rough_param.set_editor_property("parameter_name", unreal.Name("Roughness"))
    rough_param.set_editor_property("default_value", 0.82)

    metal_param = mel.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -380, 180)
    metal_param.set_editor_property("parameter_name", unreal.Name("Metallic"))
    metal_param.set_editor_property("default_value", 0.0)

    emissive_param = mel.create_material_expression(master, unreal.MaterialExpressionVectorParameter, -380, 320)
    emissive_param.set_editor_property("parameter_name", unreal.Name("EmissiveColor"))
    emissive_param.set_editor_property("default_value", unreal.LinearColor(0.0, 0.0, 0.0, 1.0))

    mel.connect_material_property(base_param, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough_param, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(metal_param, "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(emissive_param, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(master)
    _save_and_check(master_path)

    specs = {
        # Calm, low-frequency warm museum velvet-slate behind the left wordmark/tags
        "MI_FE_DisplayCaseVelvet": ((0.032, 0.036, 0.048, 1.0), 0.94, 0.0, (0.0, 0.0, 0.0, 1.0)),
        "MI_FE_WalnutPlinth": ((0.14, 0.075, 0.042, 1.0), 0.62, 0.02, (0.0, 0.0, 0.0, 1.0)),
        "MI_FE_BrassRim": ((0.56, 0.40, 0.15, 1.0), 0.34, 0.85, (0.0, 0.0, 0.0, 1.0)),
        "MI_FE_StoneKeep": ((0.36, 0.33, 0.28, 1.0), 0.86, 0.0, (0.0, 0.0, 0.0, 1.0)),
        "MI_FE_PineFoliage": ((0.08, 0.22, 0.11, 1.0), 0.90, 0.0, (0.0, 0.0, 0.0, 1.0)),
        "MI_FE_TimberPost": ((0.18, 0.11, 0.06, 1.0), 0.80, 0.0, (0.0, 0.0, 0.0, 1.0)),
        "MI_FE_LanternGlow": ((1.0, 0.78, 0.38, 1.0), 0.25, 0.0, (6.5, 4.2, 1.5, 1.0)),
        "MI_FE_WaterPond": ((0.06, 0.24, 0.30, 1.0), 0.18, 0.05, (0.01, 0.04, 0.06, 1.0)),
    }

    mats = {}
    for mi_name, (col, rough, metal, emissive) in specs.items():
        mi_path = f"{folder}/{mi_name}"
        mi = unreal.load_asset(mi_path) if unreal.EditorAssetLibrary.does_asset_exist(mi_path) else None
        if mi is None:
            mi_factory = unreal.MaterialInstanceConstantFactoryNew()
            mi = asset_tools.create_asset(mi_name, folder, unreal.MaterialInstanceConstant, mi_factory)
            if mi is None:
                raise RuntimeError(f"Failed to create {mi_path}")
        mel.set_material_instance_parent(mi, master)
        mel.set_material_instance_vector_parameter_value(mi, "BaseColor", unreal.LinearColor(*col))
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", float(rough))
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", float(metal))
        mel.set_material_instance_vector_parameter_value(mi, "EmissiveColor", unreal.LinearColor(*emissive))
        mel.update_material_instance(mi)
        _save_and_check(mi_path)
        mats[mi_name] = mi
    return mats


def _build_frontend_backdrop_level(mats):
    level_path = "/Game/System/FrontEnd/Maps/L_LyraFrontEnd"
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_sub.load_level(level_path):
        raise RuntimeError(f"Failed to load {level_path}")

    # Remove B_LoadRandomLobbyBackground, old Lyra planes/camera, and any prior FE_Diorama_* actors
    removed_labels = []
    for actor in list(actor_sub.get_all_level_actors()):
        label = actor.get_actor_label()
        cls_name = actor.get_class().get_name()
        if (
            "LoadRandomLobbyBackground" in label
            or "LoadRandomLobbyBackground" in cls_name
            or label in ("Plane", "Plane2", "CameraActor")
            or label.startswith("FE_Diorama_")
            or isinstance(actor, unreal.MordecaiFrontEndBackdropCamera)
        ):
            actor_sub.destroy_actor(actor)
            removed_labels.append(f"{label}[{cls_name}]")
    _log(f"Removed {len(removed_labels)} old/prior front-end actor(s): {removed_labels}")

    # Load meshes & cooked VerdantWilds materials
    sm_cube = unreal.load_asset("/Engine/BasicShapes/Cube")
    sm_cyl = unreal.load_asset("/Engine/BasicShapes/Cylinder")
    sm_cone = unreal.load_asset("/Engine/BasicShapes/Cone")
    sm_sphere = unreal.load_asset("/Engine/BasicShapes/Sphere")
    sm_cliff_s1 = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Meshes/SM_VW_FeltCliff_Straight_01")
    sm_cliff_s2 = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Meshes/SM_VW_FeltCliff_Straight_02")
    sm_cliff_corner = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Meshes/SM_VW_FeltCliff_OuterCorner_01")
    sm_cliff_ramp = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Meshes/SM_VW_FeltCliff_Ramp_2T_01")
    sm_pond_edge = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Meshes/SM_VW_Pond_Edge_01")

    mi_grass = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Materials/MI_VW_Grass")
    mi_path = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Materials/MI_VW_GrassToPath")

    def spawn_mesh(label, mesh, loc, rot=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0), material=None):
        a = actor_sub.spawn_actor_from_class(
            unreal.StaticMeshActor,
            unreal.Vector(*loc),
            unreal.Rotator(*rot),
        )
        a.set_actor_label(label)
        a.set_actor_scale3d(unreal.Vector(*scale))
        comp = a.static_mesh_component
        comp.set_mobility(unreal.ComponentMobility.STATIC)
        comp.set_static_mesh(mesh)
        if material is not None:
            comp.set_material(0, material)
        return a

    # Island center at (X=0, Y=230, Z=0) so Title camera frames it cleanly on right half (x >= 960)
    # while left half (x = 0..940) is calm dark velvet-slate museum backdrop.
    IY = 230.0

    # 1. Museum display-case velvet table & backdrop cyclorama (zero void / sky seams)
    spawn_mesh("FE_Diorama_CaseTable", sm_cube, (200.0, 0.0, -140.0), scale=(40.0, 50.0, 1.0), material=mats["MI_FE_DisplayCaseVelvet"])
    spawn_mesh("FE_Diorama_CaseBackWall", sm_cube, (1450.0, 0.0, 600.0), scale=(1.0, 56.0, 26.0), material=mats["MI_FE_DisplayCaseVelvet"])
    spawn_mesh("FE_Diorama_CaseLeftWall", sm_cube, (200.0, -1700.0, 600.0), scale=(36.0, 1.0, 26.0), material=mats["MI_FE_DisplayCaseVelvet"])
    spawn_mesh("FE_Diorama_CaseRightWall", sm_cube, (200.0, 1750.0, 600.0), scale=(36.0, 1.0, 26.0), material=mats["MI_FE_DisplayCaseVelvet"])

    # 2. Stepped Walnut wooden display plinth + brushed brass trim rail
    spawn_mesh("FE_Diorama_PlinthBase", sm_cube, (0.0, IY, -68.0), scale=(5.8, 5.8, 0.56), material=mats["MI_FE_WalnutPlinth"])
    spawn_mesh("FE_Diorama_PlinthUpper", sm_cube, (0.0, IY, -24.0), scale=(5.1, 5.1, 0.48), material=mats["MI_FE_WalnutPlinth"])
    spawn_mesh("FE_Diorama_BrassTrim", sm_cube, (0.0, IY, -44.0), scale=(5.32, 5.32, 0.08), material=mats["MI_FE_BrassRim"])
    spawn_mesh("FE_Diorama_BrassPlaque", sm_cube, (-258.0, IY, -26.0), scale=(0.08, 1.25, 0.24), material=mats["MI_FE_BrassRim"])

    # 3. VerdantWilds felt-diorama island base (grassy meadow + felt cliffs + stepped upper terrace)
    spawn_mesh("FE_Diorama_MeadowDeck", sm_cube, (0.0, IY, 18.0), scale=(4.5, 4.5, 0.36), material=mi_grass)
    spawn_mesh("FE_Diorama_TrailBand", sm_cube, (-50.0, IY - 30.0, 37.0), rot=(0.0, 22.0, 0.0), scale=(2.8, 0.85, 0.04), material=mi_path)

    # Ring of VerdantWilds felt cliff walls forming the upper rocky diorama outcrop (back-right of plinth)
    spawn_mesh("FE_Diorama_Cliff_CornerNW", sm_cliff_corner, (40.0, IY - 60.0, 32.0), rot=(0.0, 180.0, 0.0), scale=(0.85, 0.85, 0.72))
    spawn_mesh("FE_Diorama_Cliff_Front", sm_cliff_s1, (40.0, IY + 60.0, 32.0), rot=(0.0, -90.0, 0.0), scale=(0.85, 0.85, 0.72))
    spawn_mesh("FE_Diorama_Cliff_Side", sm_cliff_s2, (150.0, IY - 60.0, 32.0), rot=(0.0, 0.0, 0.0), scale=(0.85, 0.85, 0.72))
    spawn_mesh("FE_Diorama_Cliff_Ramp", sm_cliff_ramp, (-30.0, IY + 120.0, 32.0), rot=(0.0, 180.0, 0.0), scale=(0.55, 0.55, 0.70))
    spawn_mesh("FE_Diorama_UpperDeck", sm_cube, (115.0, IY + 45.0, 168.0), scale=(2.1, 2.2, 0.22), material=mi_grass)

    # Miniature Pond recessed on the front-left corner of the island
    spawn_mesh("FE_Diorama_PondRim", sm_pond_edge, (-115.0, IY - 95.0, 40.0), rot=(0.0, 35.0, 0.0), scale=(0.75, 0.75, 0.85))
    spawn_mesh("FE_Diorama_PondWater", sm_cyl, (-115.0, IY - 95.0, 36.0), scale=(1.15, 1.15, 0.06), material=mats["MI_FE_WaterPond"])

    # 4. Miniature stepped stone watchtower keep on upper terrace (focal landmark silhouette)
    spawn_mesh("FE_Diorama_KeepBase", sm_cyl, (115.0, IY + 55.0, 228.0), scale=(1.15, 1.15, 1.05), material=mats["MI_FE_StoneKeep"])
    spawn_mesh("FE_Diorama_KeepUpper", sm_cyl, (115.0, IY + 55.0, 305.0), scale=(0.82, 0.82, 0.72), material=mats["MI_FE_StoneKeep"])
    spawn_mesh("FE_Diorama_KeepBattlement", sm_cyl, (115.0, IY + 55.0, 348.0), scale=(0.94, 0.94, 0.18), material=mats["MI_FE_StoneKeep"])
    spawn_mesh("FE_Diorama_KeepRoof", sm_cone, (115.0, IY + 55.0, 405.0), scale=(1.05, 1.05, 1.05), material=mats["MI_FE_WalnutPlinth"])
    spawn_mesh("FE_Diorama_KeepFinial", sm_sphere, (115.0, IY + 55.0, 462.0), scale=(0.18, 0.18, 0.18), material=mats["MI_FE_BrassRim"])

    # 5. Stylized miniature diorama pine trees (layered felt cones)
    trees = [
        ("TreeA", (-40.0, IY - 145.0, 36.0), 1.05),
        ("TreeB", (55.0, IY - 155.0, 36.0), 0.85),
        ("TreeC", (165.0, IY - 85.0, 178.0), 0.92),
        ("TreeD", (-150.0, IY + 125.0, 36.0), 0.95),
        ("TreeE", (155.0, IY + 155.0, 178.0), 0.80),
    ]
    for tname, (tx, ty, tz), sc in trees:
        spawn_mesh(f"FE_Diorama_{tname}_Trunk", sm_cyl, (tx, ty, tz + 20.0 * sc), scale=(0.14 * sc, 0.14 * sc, 0.45 * sc), material=mats["MI_FE_TimberPost"])
        spawn_mesh(f"FE_Diorama_{tname}_Tier1", sm_cone, (tx, ty, tz + 68.0 * sc), scale=(0.72 * sc, 0.72 * sc, 0.85 * sc), material=mats["MI_FE_PineFoliage"])
        spawn_mesh(f"FE_Diorama_{tname}_Tier2", sm_cone, (tx, ty, tz + 112.0 * sc), scale=(0.54 * sc, 0.54 * sc, 0.72 * sc), material=mats["MI_FE_PineFoliage"])

    # 6. Miniature warm wooden signpost + glowing amber lantern along the meadow trail
    spawn_mesh("FE_Diorama_LanternPost", sm_cyl, (-85.0, IY + 25.0, 82.0), scale=(0.10, 0.10, 0.96), material=mats["MI_FE_TimberPost"])
    spawn_mesh("FE_Diorama_LanternArm", sm_cube, (-85.0, IY + 10.0, 126.0), scale=(0.08, 0.42, 0.08), material=mats["MI_FE_TimberPost"])
    spawn_mesh("FE_Diorama_LanternCore", sm_sphere, (-85.0, IY - 6.0, 114.0), scale=(0.24, 0.24, 0.28), material=mats["MI_FE_LanternGlow"])

    # 7. Museum diorama lighting (warm key + cool fill + amber lantern glow + rim + locked exposure)
    dir_light = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(-500.0, 0.0, 800.0),
        unreal.Rotator(-42.0, -52.0, 0.0),
    )
    dir_light.set_actor_label("FE_Diorama_KeyLight")
    dir_comp = dir_light.light_component
    dir_comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    dir_comp.set_intensity(3.4)
    dir_comp.set_light_color(unreal.LinearColor(1.0, 0.93, 0.82, 1.0))

    sky_light = actor_sub.spawn_actor_from_class(
        unreal.SkyLight,
        unreal.Vector(0.0, 0.0, 900.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    sky_light.set_actor_label("FE_Diorama_FillSkyLight")
    sky_comp = sky_light.light_component
    sky_comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky_comp.set_editor_property("real_time_capture", False)
    sky_comp.set_editor_property("lower_hemisphere_is_black", False)
    sky_comp.set_editor_property("lower_hemisphere_color", unreal.LinearColor(0.07, 0.08, 0.11, 1.0))
    sky_comp.set_intensity(0.55)
    sky_comp.set_light_color(unreal.LinearColor(0.62, 0.72, 0.92, 1.0))

    lantern_light = actor_sub.spawn_actor_from_class(
        unreal.PointLight,
        unreal.Vector(-85.0, IY - 6.0, 114.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    lantern_light.set_actor_label("FE_Diorama_LanternLight")
    l_comp = lantern_light.point_light_component
    l_comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    l_comp.set_intensity(14000.0)
    l_comp.set_light_color(unreal.LinearColor(1.0, 0.70, 0.28, 1.0))
    l_comp.set_attenuation_radius(560.0)

    rim_light = actor_sub.spawn_actor_from_class(
        unreal.PointLight,
        unreal.Vector(420.0, IY + 340.0, 420.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    rim_light.set_actor_label("FE_Diorama_RimLight")
    r_comp = rim_light.point_light_component
    r_comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    r_comp.set_intensity(28000.0)
    r_comp.set_light_color(unreal.LinearColor(0.85, 0.90, 1.0, 1.0))
    r_comp.set_attenuation_radius(1100.0)

    # Unbound PostProcessVolume with locked exposure so packaged builds match every capture reliably
    ppv = actor_sub.spawn_actor_from_class(
        unreal.PostProcessVolume,
        unreal.Vector(0.0, 0.0, 0.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    ppv.set_actor_label("FE_Diorama_PostProcess")
    ppv.set_editor_property("unbound", True)
    settings = ppv.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_min_brightness", True)
    settings.set_editor_property("auto_exposure_min_brightness", 1.0)
    settings.set_editor_property("override_auto_exposure_max_brightness", True)
    settings.set_editor_property("auto_exposure_max_brightness", 1.0)
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", 0.35)
    settings.set_editor_property("override_vignette_intensity", True)
    settings.set_editor_property("vignette_intensity", 0.35)
    ppv.set_editor_property("settings", settings)

    # 8. AMordecaiFrontEndBackdropCamera (AutoActivateForPlayer = Player0)
    # Title transform frames island cleanly on right half (x >= 960), calm velvet left (x = 0..940).
    # Expedition transform glides smoothly to center the island behind the translucent veil.
    title_loc = unreal.Vector(-1220.0, -55.0, 620.0)
    title_rot = unreal.Rotator(-22.5, 2.0, 0.0)
    exp_loc = unreal.Vector(-1160.0, IY, 590.0)
    exp_rot = unreal.Rotator(-21.5, 0.0, 0.0)

    cam = actor_sub.spawn_actor_from_class(
        unreal.MordecaiFrontEndBackdropCamera,
        title_loc,
        title_rot,
    )
    cam.set_actor_label("FE_Diorama_BackdropCamera")
    cam.set_editor_property("auto_activate_for_player", unreal.AutoReceiveInput.PLAYER0)
    cam.set_editor_property("title_camera_transform", unreal.Transform(title_loc, title_rot, unreal.Vector(1.0, 1.0, 1.0)))
    cam.set_editor_property("expedition_camera_transform", unreal.Transform(exp_loc, exp_rot, unreal.Vector(1.0, 1.0, 1.0)))
    cam.set_editor_property("view_blend_speed", 3.5)
    cam.set_editor_property("ambient_sway_amplitude_cm", 12.0)
    cam.set_editor_property("ambient_sway_period_seconds", 10.0)
    cam.camera_component.set_field_of_view(40.0)

    if not level_sub.save_current_level():
        raise RuntimeError(f"Failed to save {level_path}")
    _log(f"Saved {level_path} with toy-island diorama backdrop and AMordecaiFrontEndBackdropCamera")

    # Reopen DevTestMap as the editor's active map
    level_sub.load_level("/MordecaiCore/Game/Maps/DevTestMap")


def _run():
    if unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world() is not None:
        raise RuntimeError("Stop PIE before running setup_us118_front_end_content.py")

    _log("=== Starting US-118 Front-End Content Authoring ===")
    _update_frontend_state_component()
    _update_frontend_experience()
    _upsert_dev_playlist(
        "DA_Mordecai_MovementTest",
        "/MordecaiCore/Game/Maps/MovementTestMap",
        "Movement Test",
        "Dev test map",
        "Enemy-free movement and traversal test floor.",
    )
    _upsert_dev_playlist(
        "DA_Mordecai_CombatTest",
        "/MordecaiCore/Game/Maps/CombatTestMap",
        "Combat Test",
        "Dev test map",
        "Test dummy and fixed-cadence attacker arena.",
    )
    _create_frontend_actions_datatable()
    _create_loading_tips_datatable()
    mats = _ensure_diorama_materials()
    _build_frontend_backdrop_level(mats)
    _log("=== US-118 Front-End Content Authoring: PASS ===")


_run()
del _run
