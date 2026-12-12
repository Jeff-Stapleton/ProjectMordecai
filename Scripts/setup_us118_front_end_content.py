"""Idempotent Unreal Editor script to author and save all US-118 front-end content (Round 2).

Creates / updates and saves:
  1. /Game/UI/B_LyraFrontendStateComponent (P2):
       MainScreenClass       = /Script/LyraGame.MordecaiTitleScreenWidget
       PressStartScreenClass = None (drops W_LyraStartup)
  2. /Game/System/FrontEnd/B_LyraFrontEnd_Experience (P2 / #61):
       Removes GameFeatureAction_SplitscreenConfig
  3. /MordecaiCore/System/Playlists/DA_Mordecai_MovementTest (P4, ExtraArgs={"bIsDevOnly": "true", "DevSortOrder": "1"})
     /MordecaiCore/System/Playlists/DA_Mordecai_CombatTest   (P4, ExtraArgs={"bIsDevOnly": "true", "DevSortOrder": "2"})
       Exact ExpeditionSelect card copy:
         - "MovementTestMap" / "An enemy-free floor with steps."
         - "CombatTestMap" / "A passive TestDummy and a fixed-cadence TestAttacker."
       (Leaves DA_Mordecai_Arena untouched.)
  4. /MordecaiCore/UI/TinTally/DT_MordecaiFrontEndActions (P6, FCommonInputActionDataBase)
  5. /MordecaiCore/UI/TinTally/DT_LoadingTips (P8, FMordecaiLoadingTipRow — exact 4 LoadingScreen card tips)
  6. /MordecaiCore/Environment/FrontEnd/M_FE_DioramaBase + token-derived MI_FE_* materials
     and /MordecaiCore/Environment/FrontEnd/L_MordecaiFrontEndBackdrop (P1),
     referenced as an AlwaysLoaded streaming sublevel by /Game/System/FrontEnd/Maps/L_LyraFrontEnd:
       - Colours derived directly from Design/TinTally/ds/tokens.json world-*/biome-* tokens
       - Toy island on a tin plinth in a dark display case: grass, sand path, pond, trees, rocks, bush, posts,
         plus the Automation-Age counting machine relic gone to moss and still printing a ticket
       - Zero point lights (light pool via PostProcessVolume vignette + DirectionalLight + SkyLight)
       - AMordecaiFrontEndBackdropCamera at game diorama pitch (-50, 0, 0), FOV 60, no sway, no Title dolly;
         framed strictly in the right-hand area (nothing at x < 980 on 1920 px reference)

Runs INSIDE Unreal Editor via Scripts/ue_remote_exec.py (must not run during PIE).
"""

import json
import os
import unreal


def _log(msg):
    print(f"[US118Setup] {msg}")


def _srgb_channel_to_linear(c):
    if c <= 0.04045:
        return c / 12.92
    return ((c + 0.055) / 1.055) ** 2.4


def _hex_to_linear_color(hex_str):
    s = hex_str.strip().lstrip("#")
    if len(s) != 6:
        raise ValueError(f"Expected 6-digit hex color, got {hex_str!r}")
    r = _srgb_channel_to_linear(int(s[0:2], 16) / 255.0)
    g = _srgb_channel_to_linear(int(s[2:4], 16) / 255.0)
    b = _srgb_channel_to_linear(int(s[4:6], 16) / 255.0)
    return unreal.LinearColor(r, g, b, 1.0)


def _load_world_biome_tokens():
    project_dir = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    tokens_path = os.path.normpath(os.path.join(project_dir, "Design", "TinTally", "ds", "project", "tokens.json"))
    with open(tokens_path, "r", encoding="utf-8") as fh:
        data = json.load(fh)
    raw_tokens = {}

    def _walk(obj):
        if isinstance(obj, dict):
            name = obj.get("name")
            val = obj.get("value")
            if isinstance(name, str) and val is not None:
                if isinstance(val, str):
                    raw_tokens[name] = val.strip()
                elif isinstance(val, dict) and isinstance(val.get("diorama"), str):
                    raw_tokens[name] = val["diorama"].strip()
            for v in obj.values():
                if isinstance(v, (dict, list)):
                    _walk(v)
        elif isinstance(obj, list):
            for item in obj:
                _walk(item)

    _walk(data)
    found = {}
    for k, v in raw_tokens.items():
        cur = v
        for _ in range(5):
            if cur.startswith("{") and cur.endswith("}"):
                cur = raw_tokens.get(cur[1:-1], cur)
            else:
                break
        if cur.startswith("#") and len(cur) == 7:
            found[k] = cur

    required = [
        "world-night",
        "world-night-dot",
        "world-dark",
        "world-grass",
        "world-grass-dot",
        "world-sand",
        "world-sand-dot",
        "world-light",
        "world-snow",
        "biome-verdant",
        "biome-crystal",
        "biome-withered",
    ]
    missing = [k for k in required if k not in found]
    if missing:
        raise RuntimeError(f"Missing required world/biome tokens in {tokens_path}: {missing}")
    _log(f"Loaded {len(required)} world-*/biome-* tokens from tokens.json")
    return {k: _hex_to_linear_color(found[k]) for k in required}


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


def _upsert_dev_playlist(asset_name, map_path, title, subtitle, description, sort_order):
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
    asset.set_editor_property("extra_args", {"bIsDevOnly": "true", "DevSortOrder": str(sort_order)})

    _save_and_check(full_path)
    reloaded = unreal.load_asset(full_path)
    extra = dict(reloaded.get_editor_property("extra_args") or {})
    if extra.get("bIsDevOnly") != "true" or extra.get("DevSortOrder") != str(sort_order):
        raise RuntimeError(f"{full_path} ExtraArgs did not persist: {extra}")
    _log(f"Playlist {full_path} verified (title={title!r}, desc={description!r}, extra_args={extra})")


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
    # P8: Exact 4 tips from Design/TinTally/ds/project/components/LoadingScreen/README.md (38-41)
    rows = [
        {
            "Name": "Tip_Pickup",
            "KBMKey": {"KeyName": "F"},
            "GamepadKey": {"KeyName": "Gamepad_FaceButton_Left"},
            "TipText": "Pick up items. You can carry everything you find.",
        },
        {
            "Name": "Tip_Inventory",
            "KBMKey": {"KeyName": "I"},
            "GamepadKey": {"KeyName": "None"},
            "TipText": "Open your Inventory. Press I again to close it.",
        },
        {
            "Name": "Tip_HeavyAttack",
            "KBMKey": {"KeyName": "None"},
            "GamepadKey": {"KeyName": "None"},
            "TipText": "Hold the attack for 0.4 s for a heavy attack.",
        },
        {
            "Name": "Tip_Stamina",
            "KBMKey": {"KeyName": "None"},
            "GamepadKey": {"KeyName": "None"},
            "TipText": "Low stamina weakens your actions. It never blocks them.",
        },
    ]
    _upsert_datatable(
        "/MordecaiCore/UI/TinTally",
        "DT_LoadingTips",
        unreal.MordecaiLoadingTipRow.static_struct(),
        rows,
    )


def _ensure_diorama_materials(tokens):
    folder = "/MordecaiCore/Environment/FrontEnd"
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        unreal.EditorAssetLibrary.make_directory(folder)

    # Remove superseded Round-1 invented materials (Keep, Lantern, Pines, ad-hoc colors)
    obsolete = (
        "MI_FE_StoneKeep",
        "MI_FE_LanternGlow",
        "MI_FE_PineFoliage",
        "MI_FE_WalnutPlinth",
        "MI_FE_BrassRim",
        "MI_FE_TimberPost",
        "MI_FE_DisplayCaseVelvet",
        "MI_FE_WaterPond",
    )
    for name in obsolete:
        path = f"{folder}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)
            _log(f"Deleted superseded material {path}")

    master_path = f"{folder}/M_FE_DioramaBase"
    mel = unreal.MaterialEditingLibrary
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

    master = unreal.load_asset(master_path) if unreal.EditorAssetLibrary.does_asset_exist(master_path) else None
    if master is None:
        mat_factory = unreal.MaterialFactoryNew()
        master = asset_tools.create_asset("M_FE_DioramaBase", folder, unreal.Material, mat_factory)
        if master is None:
            raise RuntimeError(f"Failed to create {master_path}")

    mel.delete_all_material_expressions(master)

    base_param = mel.create_material_expression(master, unreal.MaterialExpressionVectorParameter, -380, -140)
    base_param.set_editor_property("parameter_name", unreal.Name("BaseColor"))
    base_param.set_editor_property("default_value", tokens["world-night"])

    rough_param = mel.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -380, 60)
    rough_param.set_editor_property("parameter_name", unreal.Name("Roughness"))
    rough_param.set_editor_property("default_value", 0.85)

    metal_param = mel.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -380, 180)
    metal_param.set_editor_property("parameter_name", unreal.Name("Metallic"))
    metal_param.set_editor_property("default_value", 0.0)

    mel.connect_material_property(base_param, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough_param, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(metal_param, "", unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(master)
    _save_and_check(master_path)

    # Every material color comes directly from tokens.json world-*/biome-* tokens (P1)
    specs = {
        "MI_FE_WorldNight": (tokens["world-night"], 0.94, 0.0),
        "MI_FE_WorldDarkPlinth": (tokens["world-night-dot"], 0.45, 0.55),
        "MI_FE_WorldDarkTrim": (tokens["world-dark"], 0.42, 0.65),
        "MI_FE_WorldGrass": (tokens["world-grass"], 0.88, 0.0),
        "MI_FE_WorldGrassDot": (tokens["world-grass-dot"], 0.90, 0.0),
        "MI_FE_BiomeVerdant": (tokens["biome-verdant"], 0.92, 0.0),
        "MI_FE_WorldSand": (tokens["world-sand"], 0.86, 0.0),
        "MI_FE_WorldSandDot": (tokens["world-sand-dot"], 0.84, 0.0),
        "MI_FE_BiomeCrystal": (tokens["biome-crystal"], 0.16, 0.05),
        "MI_FE_BiomeWithered": (tokens["biome-withered"], 0.82, 0.10),
        "MI_FE_WorldLight": (tokens["world-light"], 0.72, 0.05),
        "MI_FE_WorldSnow": (tokens["world-snow"], 0.78, 0.0),
    }

    mats = {}
    for mi_name, (col, rough, metal) in specs.items():
        mi_path = f"{folder}/{mi_name}"
        mi = unreal.load_asset(mi_path) if unreal.EditorAssetLibrary.does_asset_exist(mi_path) else None
        if mi is None:
            mi_factory = unreal.MaterialInstanceConstantFactoryNew()
            mi = asset_tools.create_asset(mi_name, folder, unreal.MaterialInstanceConstant, mi_factory)
            if mi is None:
                raise RuntimeError(f"Failed to create {mi_path}")
        mel.set_material_instance_parent(mi, master)
        mel.set_material_instance_vector_parameter_value(mi, "BaseColor", col)
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", float(rough))
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", float(metal))
        mel.update_material_instance(mi)
        _save_and_check(mi_path)
        mats[mi_name] = mi
    return mats


def _build_mordecai_backdrop_sublevel(mats, tokens):
    """Build /MordecaiCore/Environment/FrontEnd/L_MordecaiFrontEndBackdrop (P1).

    All backdrop geometry, relic, lighting, post-process, and AMordecaiFrontEndBackdropCamera
    live under /MordecaiCore/ and are referenced by L_LyraFrontEnd as an AlwaysLoaded sublevel.
    """
    sublevel_path = "/MordecaiCore/Environment/FrontEnd/L_MordecaiFrontEndBackdrop"
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if unreal.EditorAssetLibrary.does_asset_exist(sublevel_path):
        if not level_sub.load_level(sublevel_path):
            raise RuntimeError(f"Failed to load existing sublevel {sublevel_path}")
        for actor in list(actor_sub.get_all_level_actors()):
            cls_name = actor.get_class().get_name()
            if cls_name not in ("WorldSettings", "Brush", "DefaultPhysicsVolume"):
                actor_sub.destroy_actor(actor)
    else:
        if not level_sub.new_level(sublevel_path):
            raise RuntimeError(f"Failed to create sublevel {sublevel_path}")

    sm_cube = unreal.load_asset("/Engine/BasicShapes/Cube")
    sm_cyl = unreal.load_asset("/Engine/BasicShapes/Cylinder")
    sm_sphere = unreal.load_asset("/Engine/BasicShapes/Sphere")
    sm_pond_edge = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Meshes/SM_VW_Pond_Edge_01")
    mi_grass = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Materials/MI_VW_Grass")
    mi_path = unreal.load_asset("/MordecaiCore/World/Terrain/VerdantWilds/Materials/MI_VW_GrassToPath")

    def spawn_mesh(label, mesh, loc, pitch=0.0, yaw=0.0, roll=0.0, scale=(1.0, 1.0, 1.0), material=None, tags=()):
        # Always pass keyword arguments to unreal.Rotator (positional order is roll, pitch, yaw!)
        a = actor_sub.spawn_actor_from_class(
            unreal.StaticMeshActor,
            unreal.Vector(*loc),
            unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw),
        )
        a.set_actor_label(label)
        a.set_actor_scale3d(unreal.Vector(*scale))
        all_tags = [unreal.Name(label)] + [unreal.Name(t) for t in tags]
        a.set_editor_property("tags", all_tags)
        comp = a.static_mesh_component
        comp.set_mobility(unreal.ComponentMobility.STATIC)
        comp.set_static_mesh(mesh)
        if material is not None:
            comp.set_material(0, material)
        return a

    ISLAND_TAG = ("MordecaiFrontEndIsland",)
    RELIC_TAGS = ("MordecaiFrontEndIsland", "MordecaiFrontEndRelic")

    # 1. Dark museum display-case floor & back/side cyclorama (world-night; NOT tagged as island)
    spawn_mesh("FE_Diorama_DisplayCase_Floor", sm_cube, (0.0, 0.0, -140.0), scale=(55.0, 55.0, 1.0), material=mats["MI_FE_WorldNight"])
    spawn_mesh("FE_Diorama_DisplayCase_BackWall", sm_cube, (1600.0, 0.0, 700.0), scale=(1.0, 60.0, 30.0), material=mats["MI_FE_WorldNight"])
    spawn_mesh("FE_Diorama_DisplayCase_LeftWall", sm_cube, (0.0, -1900.0, 700.0), scale=(40.0, 1.0, 30.0), material=mats["MI_FE_WorldNight"])
    spawn_mesh("FE_Diorama_DisplayCase_RightWall", sm_cube, (0.0, 1900.0, 700.0), scale=(40.0, 1.0, 30.0), material=mats["MI_FE_WorldNight"])

    # 2. Tin plinth centered at (0, 0, 0) within X[-265..265], Y[-280..280], Z[-85..0]
    spawn_mesh("FE_Diorama_TinPlinth_Base", sm_cube, (0.0, 0.0, -64.0), scale=(5.3, 5.6, 0.42), material=mats["MI_FE_WorldDarkPlinth"], tags=ISLAND_TAG)
    spawn_mesh("FE_Diorama_TinPlinth_Body", sm_cube, (0.0, 0.0, -24.0), scale=(4.9, 5.2, 0.42), material=mats["MI_FE_WorldDarkTrim"], tags=ISLAND_TAG)
    spawn_mesh("FE_Diorama_TinPlinth_Lip", sm_cube, (0.0, 0.0, -4.0), scale=(5.1, 5.4, 0.08), material=mats["MI_FE_WorldDarkPlinth"], tags=ISLAND_TAG)

    # 3. Toy-island top face: core diorama grass deck, sand path, recessed pond (TitleScreen/README.md)
    spawn_mesh("FE_Diorama_GrassDeck", sm_cube, (0.0, 0.0, 14.0), scale=(4.6, 4.9, 0.28), material=mi_grass or mats["MI_FE_WorldGrass"], tags=ISLAND_TAG)
    spawn_mesh("FE_Diorama_GrassTerrace", sm_cube, (95.0, 75.0, 36.0), scale=(2.1, 2.2, 0.22), material=mi_grass or mats["MI_FE_WorldGrass"], tags=ISLAND_TAG)
    spawn_mesh("FE_Diorama_SandPath_Main", sm_cube, (-30.0, -35.0, 29.0), yaw=18.0, scale=(3.0, 0.85, 0.03), material=mi_path or mats["MI_FE_WorldSand"], tags=ISLAND_TAG)
    spawn_mesh("FE_Diorama_SandPath_Spur", sm_cube, (-95.0, 55.0, 29.0), yaw=-26.0, scale=(1.5, 0.65, 0.03), material=mats["MI_FE_WorldSand"], tags=ISLAND_TAG)

    # Pond (biome-crystal water inside SM_VW_Pond_Edge_01 rim)
    if sm_pond_edge is not None:
        spawn_mesh("FE_Diorama_PondRim", sm_pond_edge, (-110.0, -110.0, 32.0), yaw=30.0, scale=(0.68, 0.68, 0.72), tags=ISLAND_TAG)
    spawn_mesh("FE_Diorama_PondWater", sm_cyl, (-110.0, -110.0, 29.5), scale=(1.05, 1.05, 0.05), material=mats["MI_FE_BiomeCrystal"], tags=ISLAND_TAG)

    # 4. Core diorama props: rounded trees, rocks, a bush, timber posts (NO Keep, NO pines, NO lantern)
    trees = [
        ("TreeA", (125.0, -145.0, 28.0), 1.05),
        ("TreeB", (155.0, 155.0, 47.0), 0.90),
        ("TreeC", (-145.0, 135.0, 28.0), 0.85),
    ]
    for tname, (tx, ty, tz), sc in trees:
        spawn_mesh(f"FE_Diorama_{tname}_Trunk", sm_cyl, (tx, ty, tz + 26.0 * sc), scale=(0.18 * sc, 0.18 * sc, 0.52 * sc), material=mats["MI_FE_WorldSandDot"], tags=ISLAND_TAG)
        spawn_mesh(f"FE_Diorama_{tname}_CanopyMain", sm_sphere, (tx, ty, tz + 76.0 * sc), scale=(0.88 * sc, 0.88 * sc, 0.74 * sc), material=mats["MI_FE_WorldGrass"], tags=ISLAND_TAG)
        spawn_mesh(f"FE_Diorama_{tname}_CanopySide", sm_sphere, (tx - 24.0 * sc, ty + 20.0 * sc, tz + 64.0 * sc), scale=(0.56 * sc, 0.56 * sc, 0.52 * sc), material=mats["MI_FE_WorldGrassDot"], tags=ISLAND_TAG)

    # Rocks (biome-withered)
    spawn_mesh("FE_Diorama_Rock_01", sm_sphere, (-25.0, -155.0, 38.0), yaw=15.0, scale=(0.62, 0.48, 0.34), material=mats["MI_FE_BiomeWithered"], tags=ISLAND_TAG)
    spawn_mesh("FE_Diorama_Rock_02", sm_sphere, (150.0, -45.0, 40.0), yaw=-20.0, scale=(0.54, 0.42, 0.30), material=mats["MI_FE_BiomeWithered"], tags=ISLAND_TAG)
    spawn_mesh("FE_Diorama_Rock_03", sm_sphere, (-165.0, 20.0, 35.0), yaw=40.0, scale=(0.42, 0.36, 0.24), material=mats["MI_FE_BiomeWithered"], tags=ISLAND_TAG)

    # Bush (world-grass-dot)
    spawn_mesh("FE_Diorama_Bush_Main", sm_sphere, (-135.0, -25.0, 42.0), scale=(0.65, 0.58, 0.44), material=mats["MI_FE_WorldGrassDot"], tags=ISLAND_TAG)
    spawn_mesh("FE_Diorama_Bush_Cluster", sm_sphere, (-155.0, -45.0, 38.0), scale=(0.45, 0.44, 0.34), material=mats["MI_FE_BiomeVerdant"], tags=ISLAND_TAG)

    # Posts (world-sand-dot)
    for idx, (px, py) in enumerate(((-95.0, 12.0), (-45.0, 88.0), (20.0, -110.0)), start=1):
        spawn_mesh(f"FE_Diorama_Post_{idx:02d}", sm_cyl, (px, py, 48.0), scale=(0.11, 0.11, 0.44), material=mats["MI_FE_WorldSandDot"], tags=ISLAND_TAG)

    # 5. THE RELIC: Automation-Age counting machine gone to moss, still printing a ticket (TitleScreen/README.md)
    # Positioned prominently on the upper grass terrace facing the diorama camera
    rx, ry, rz = 65.0, 45.0, 48.0
    spawn_mesh("FE_Diorama_Relic_CountingMachine_Base", sm_cube, (rx, ry, rz + 18.0), yaw=-18.0, scale=(1.15, 1.35, 0.38), material=mats["MI_FE_WorldDarkTrim"], tags=RELIC_TAGS)
    spawn_mesh("FE_Diorama_Relic_CountingMachine_Body", sm_cube, (rx + 10.0, ry + 6.0, rz + 58.0), yaw=-18.0, scale=(0.95, 1.15, 0.68), material=mats["MI_FE_WorldDarkPlinth"], tags=RELIC_TAGS)
    spawn_mesh("FE_Diorama_Relic_CountingMachine_DialFace", sm_cube, (rx - 34.0, ry - 10.0, rz + 66.0), pitch=-28.0, yaw=-18.0, scale=(0.14, 0.92, 0.44), material=mats["MI_FE_WorldLight"], tags=RELIC_TAGS)
    spawn_mesh("FE_Diorama_Relic_CountingMachine_Rollers", sm_cyl, (rx + 6.0, ry + 5.0, rz + 98.0), pitch=90.0, yaw=-18.0, scale=(0.24, 0.24, 1.05), material=mats["MI_FE_BiomeWithered"], tags=RELIC_TAGS)
    spawn_mesh("FE_Diorama_Relic_CountingMachine_Crank", sm_cyl, (rx + 8.0, ry + 72.0, rz + 60.0), pitch=90.0, yaw=-18.0, scale=(0.14, 0.14, 0.30), material=mats["MI_FE_WorldSandDot"], tags=RELIC_TAGS)
    # Overgrown moss clusters creeping across the relic
    spawn_mesh("FE_Diorama_Relic_CountingMachine_MossA", sm_sphere, (rx + 36.0, ry - 38.0, rz + 86.0), scale=(0.54, 0.46, 0.32), material=mats["MI_FE_BiomeVerdant"], tags=RELIC_TAGS)
    spawn_mesh("FE_Diorama_Relic_CountingMachine_MossB", sm_sphere, (rx + 42.0, ry + 34.0, rz + 46.0), scale=(0.48, 0.42, 0.36), material=mats["MI_FE_WorldGrass"], tags=RELIC_TAGS)
    spawn_mesh("FE_Diorama_Relic_CountingMachine_MossC", sm_sphere, (rx - 18.0, ry + 48.0, rz + 92.0), scale=(0.38, 0.32, 0.24), material=mats["MI_FE_BiomeVerdant"], tags=RELIC_TAGS)
    # Crisp paper ticket still printing out of the roller slot down toward the grass
    spawn_mesh("FE_Diorama_Relic_CountingMachine_Ticket", sm_cube, (rx - 44.0, ry - 14.0, rz + 46.0), pitch=-38.0, yaw=-18.0, scale=(0.76, 0.42, 0.03), material=mats["MI_FE_WorldSnow"], tags=RELIC_TAGS)
    spawn_mesh("FE_Diorama_Relic_CountingMachine_TicketTail", sm_cube, (rx - 86.0, ry - 28.0, rz + 20.0), pitch=-8.0, yaw=-18.0, scale=(0.64, 0.42, 0.025), material=mats["MI_FE_WorldSnow"], tags=RELIC_TAGS)

    # 6. Lighting: DirectionalLight + SkyLight + PostProcessVolume light pool (ZERO PointLights per P1)
    dir_light = actor_sub.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(-500.0, 0.0, 900.0),
        unreal.Rotator(roll=0.0, pitch=-55.0, yaw=-35.0),
    )
    dir_light.set_actor_label("FE_Diorama_KeyLight")
    dir_comp = dir_light.light_component
    dir_comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    dir_comp.set_intensity(6.2)
    dir_comp.set_light_color(tokens["world-light"])

    sky_light = actor_sub.spawn_actor_from_class(
        unreal.SkyLight,
        unreal.Vector(0.0, 0.0, 900.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    sky_light.set_actor_label("FE_Diorama_FillSkyLight")
    sky_comp = sky_light.light_component
    sky_comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky_comp.set_editor_property("real_time_capture", False)
    sky_comp.set_editor_property("lower_hemisphere_is_black", False)
    sky_comp.set_editor_property("lower_hemisphere_color", tokens["world-night"])
    sky_comp.set_intensity(1.8)
    sky_comp.set_light_color(tokens["biome-crystal"])

    # Light pool & locked exposure via PostProcessVolume (no point lights)
    ppv = actor_sub.spawn_actor_from_class(
        unreal.PostProcessVolume,
        unreal.Vector(0.0, 0.0, 0.0),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
    )
    ppv.set_actor_label("FE_Diorama_PostProcess")
    ppv.set_editor_property("unbound", True)
    settings = ppv.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_min_brightness", True)
    settings.set_editor_property("auto_exposure_min_brightness", 1.0)
    settings.set_editor_property("override_auto_exposure_max_brightness", True)
    settings.set_editor_property("auto_exposure_max_brightness", 1.0)
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", 0.95)
    settings.set_editor_property("override_vignette_intensity", True)
    settings.set_editor_property("vignette_intensity", 0.40)
    ppv.set_editor_property("settings", settings)

    # 7. AMordecaiFrontEndBackdropCamera — exact game diorama pitch (-50, 0, 0), FOV 60, no sway, no Title dolly.
    # Pure forward dolly-in on ExpeditionSelect only (preserving pitch -50, yaw 0, roll 0).
    diorama_rot = unreal.Rotator(roll=0.0, pitch=-50.0, yaw=0.0)
    title_loc = unreal.Vector(-1125.0, -430.0, 1360.0)
    exp_loc = unreal.Vector(-1009.0, -430.0, 1222.0)

    cam = actor_sub.spawn_actor_from_class(
        unreal.MordecaiFrontEndBackdropCamera,
        title_loc,
        diorama_rot,
    )
    cam.set_actor_label("FE_Diorama_BackdropCamera")
    cam.set_editor_property("auto_activate_for_player", unreal.AutoReceiveInput.PLAYER0)
    cam.set_editor_property("title_camera_transform", unreal.Transform(title_loc, diorama_rot, unreal.Vector(1.0, 1.0, 1.0)))
    cam.set_editor_property("expedition_camera_transform", unreal.Transform(exp_loc, diorama_rot, unreal.Vector(1.0, 1.0, 1.0)))
    cam.set_editor_property("view_blend_speed", 4.0)
    cam.camera_component.set_field_of_view(60.0)

    if not level_sub.save_current_level():
        raise RuntimeError(f"Failed to save {sublevel_path}")
    _log(f"Saved diorama sublevel {sublevel_path} (pitch=-50, yaw=0, roll=0, FOV=60, zero point lights, relic included)")
    return sublevel_path


def _wire_frontend_map_to_sublevel(sublevel_path):
    """Strip legacy/direct actors from L_LyraFrontEnd and reference L_MordecaiFrontEndBackdrop as AlwaysLoaded."""
    level_path = "/Game/System/FrontEnd/Maps/L_LyraFrontEnd"
    level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if not level_sub.load_level(level_path):
        raise RuntimeError(f"Failed to load {level_path}")

    # Destroy any legacy Lyra actors or directly-placed FE_Diorama_* / BackdropCamera actors in L_LyraFrontEnd
    removed = []
    for actor in list(actor_sub.get_all_level_actors()):
        outer_path = actor.get_outer().get_path_name() if actor.get_outer() else ""
        if "L_LyraFrontEnd" not in outer_path:
            continue
        label = actor.get_actor_label()
        cls_name = actor.get_class().get_name()
        if (
            "LoadRandomLobbyBackground" in label
            or "LoadRandomLobbyBackground" in cls_name
            or label in ("Plane", "Plane2", "CameraActor")
            or label.startswith("FE_Diorama_")
            or isinstance(actor, (unreal.MordecaiFrontEndBackdropCamera, unreal.PointLight))
        ):
            actor_sub.destroy_actor(actor)
            removed.append(f"{label}[{cls_name}]")
    _log(f"Cleaned {len(removed)} direct/legacy actor(s) from {level_path}")

    # Attach L_MordecaiFrontEndBackdrop as an AlwaysLoaded streaming sublevel if not already present
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    already_attached = False
    for lvl in list(unreal.EditorLevelUtils.get_levels(world) or []):
        pkg = lvl.get_path_name() if lvl else ""
        if sublevel_path.lower() in pkg.lower():
            already_attached = True
            break

    if not already_attached:
        added = unreal.EditorLevelUtils.add_level_to_world(
            world,
            sublevel_path,
            unreal.LevelStreamingAlwaysLoaded,
        )
        if added is None:
            raise RuntimeError(f"Failed to attach streaming sublevel {sublevel_path} to {level_path}")
        _log(f"Attached AlwaysLoaded streaming sublevel {sublevel_path} to {level_path}")
    else:
        _log(f"Streaming sublevel {sublevel_path} already attached to {level_path}")

    if not level_sub.save_all_dirty_levels():
        raise RuntimeError(f"Failed to save dirty levels for {level_path}")
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    _log(f"Saved {level_path} referencing {sublevel_path}")

    # Reopen DevTestMap as the editor's active map
    level_sub.load_level("/MordecaiCore/Game/Maps/DevTestMap")


def _run():
    if unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world() is not None:
        raise RuntimeError("Stop PIE before running setup_us118_front_end_content.py")

    _log("=== Starting US-118 Front-End Content Authoring (Round 2) ===")
    tokens = _load_world_biome_tokens()
    _update_frontend_state_component()
    _update_frontend_experience()
    _upsert_dev_playlist(
        "DA_Mordecai_MovementTest",
        "/MordecaiCore/Game/Maps/MovementTestMap",
        "MovementTestMap",
        "Dev test map",
        "An enemy-free floor with steps.",
        sort_order=1,
    )
    _upsert_dev_playlist(
        "DA_Mordecai_CombatTest",
        "/MordecaiCore/Game/Maps/CombatTestMap",
        "CombatTestMap",
        "Dev test map",
        "A passive TestDummy and a fixed-cadence TestAttacker.",
        sort_order=2,
    )
    _create_frontend_actions_datatable()
    _create_loading_tips_datatable()
    mats = _ensure_diorama_materials(tokens)
    sublevel_path = _build_mordecai_backdrop_sublevel(mats, tokens)
    _wire_frontend_map_to_sublevel(sublevel_path)
    _log("=== US-118 Front-End Content Authoring (Round 2): PASS ===")


_run()
del _run
