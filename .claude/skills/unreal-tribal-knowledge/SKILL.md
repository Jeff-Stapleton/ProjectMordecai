---
name: unreal-tribal-knowledge
description: >
  Hard-won lessons from debugging UE5/Lyra/Mordecai. Read this before any
  editor-facing, asset-configuration, packaging or playtest work. If you solve a non-obvious problem
  during your session, ADD it here so future agents don't repeat the same fight.
---

# Unreal Tribal Knowledge

Lessons learned the hard way. Each entry is a problem that cost significant debugging time and its root cause + fix.

**IMPORTANT — Contributing rule:** Any agent that encounters a non-obvious problem and solves it MUST add the lesson to this file before finishing the task. Format: `### Short title`, then Problem / Root Cause / Fix sections. This is how we prevent repeating mistakes.

---

## Lyra Experience System

### Experiences must be Blueprint classes, not DataAsset instances

**Problem:** `EXPERIENCE: Wanted to use LyraExperienceDefinition:B_MordecaiDevExperience but couldn't find it, falling back to the default`

**Root cause:** Lyra's `DefaultGame.ini` configures the AssetManager to scan for experiences with `bHasBlueprintClasses=True`. This means the AssetManager only indexes **Blueprint classes** derived from `ULyraExperienceDefinition`, not plain DataAsset instances. If you create an experience via "Miscellaneous > Data Asset" instead of "Blueprint Class", the AssetManager ignores it and the GameMode falls back to `B_LyraDefaultExperience`.

**Fix:** Create experiences as Blueprint classes:
```python
bf = unreal.BlueprintFactory()
bf.set_editor_property('parent_class', unreal.LyraExperienceDefinition)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
new_bp = asset_tools.create_asset('B_MyExperience', '/My/Path', unreal.Blueprint, bf)
```
Then set properties on the CDO via `new_bp.generated_class()` → `get_default_object()` → `set_editor_property()`. Compile twice (properties can reset on first compile).

### Experience scan paths must include your plugin directory

**Problem:** Even with a correct Blueprint experience, it's not found if it lives in a GameFeature plugin content directory.

**Root cause:** The AssetManager scan in `DefaultGame.ini` only looks at `Directories=((Path="/Game/System/Experiences"))` by default. Assets in `/MordecaiCore/System/Experiences/` are invisible.

**Fix:** Add your plugin's experience directory to the scan config in `DefaultGame.ini`:
```ini
+PrimaryAssetTypesToScan=(PrimaryAssetType="LyraExperienceDefinition",...,Directories=((Path="/Game/System/Experiences"),(Path="/MordecaiCore/System/Experiences")),...)
```
Requires an Editor restart after changing. Maps and playlists in the plugin need the same treatment — see the next entry.

### Playlists and Maps in a GameFeature plugin need asset-manager scan paths

**Problem:** A player cannot reach DevTestMap from the front end (`L_LyraFrontEnd` is `GameDefaultMap`): no Mordecai tile is listed, and a playlist `MapID` for DevTestMap does not resolve. In a packaged build the map may not be cooked at all.

**Root cause:** The front end lists playlists (`LyraUserFacingExperienceDefinition`) by asking the AssetManager for that primary asset type, then travels using the playlist's `MapID` (a `Map` primary asset id) and `ExperienceID`. Lyra's stock scans cover only `/Game/UI/Temp` + `/Game/System/Playlists` (playlists) and `/Game/Maps` (maps), so anything under `/MordecaiCore/...` is invisible — same failure as the experience scan above. MordecaiCore also had no playlist asset at all.

**Fix:** In `Config/DefaultGame.ini`, append the plugin paths to the EXISTING scan entries (keep `CookRule=AlwaysCook`) and cook the map explicitly:
```ini
[/Script/Engine.AssetManagerSettings]
+PrimaryAssetTypesToScan=(PrimaryAssetType="Map",...,Directories=((Path="/Game/Maps"),(Path="/MordecaiCore/Game/Maps")),...,CookRule=AlwaysCook))
+PrimaryAssetTypesToScan=(PrimaryAssetType="LyraUserFacingExperienceDefinition",...,Directories=((Path="/Game/UI/Temp"),(Path="/Game/System/Playlists"),(Path="/MordecaiCore/System/Playlists")),...,CookRule=AlwaysCook))

[/Script/UnrealEd.ProjectPackagingSettings]
+MapsToCook=(FilePath="/MordecaiCore/Game/Maps/DevTestMap")
```
Restart the editor, then run `Scripts/create_arena_playlist.py` in the editor (via `ue_remote_exec`; idempotent) to create `/MordecaiCore/System/Playlists/DA_Mordecai_Arena` (`MapID=Map:/MordecaiCore/Game/Maps/DevTestMap`, `ExperienceID=LyraExperienceDefinition:B_MordecaiArenaExperience`, `bShowInFrontEnd=True`). The `Map` primary asset name is the FULL package path (Lyra's own playlists use e.g. `Map:/ShooterCore/Maps/L_ShooterGym`); a short `Map:DevTestMap` never resolves, and the front-end tile fails with "Can't find asset data for MapID". Unlike experiences, playlists are plain DataAsset instances (`bHasBlueprintClasses=False`), so `DataAssetFactory` is correct here. The script FAILS if the map or experience is registered under a different id, and only WARNs if the AssetManager does not list the playlist/map/experience yet — that means the editor has not been restarted since the ini change. Commit the new `.uasset` (see "Python-created content that is never saved and committed does not exist"). Every new Mordecai map that a player is meant to reach needs a playlist (or another player-reachable route) to count as playable. Test fixture maps (`MovementTestMap`, `CombatTestMap`) are the exception: playtests launch them by `--map`, players never reach them, and they need no playlist. See "Test maps per playtest" under Real-Input Playtests.

### ExperienceOverride for PIE (Developer Settings)

> **WARNING — PIE ONLY.** Lyra reads `ExperienceOverride` only when `World->IsPlayInEditor()` (`ALyraGameMode::HandleMatchAssignmentIfNotExpectingOne`). In a packaged build or a standalone `-game` launch it does nothing, and a map that relies on it silently loads `B_LyraDefaultExperience`. Use it only as a PIE convenience — never as the way a map gets its experience. See "Packaged builds load B_LyraDefaultExperience on Mordecai maps" below.

**Problem:** `DefaultGameplayExperience` on World Settings is a `TSoftClassPtr` with `EditDefaultsOnly` — can't be set via Python on instances.

**Root cause:** The property only accepts Blueprint class references and is restricted to archetype editing.

**Fix:** Use `LyraDeveloperSettings::ExperienceOverride` instead — it uses `FPrimaryAssetId` (works with both Blueprints and DataAssets) and has **higher priority** than World Settings for PIE:
```python
ds = unreal.get_default_object(unreal.LyraDeveloperSettings)
asset_id = unreal.PrimaryAssetId()
asset_id.primary_asset_type = unreal.PrimaryAssetType('LyraExperienceDefinition')
asset_id.primary_asset_name = unreal.Name('B_MyExperience')
ds.set_editor_property('experience_override', asset_id)
```
Also set it in `Config/DefaultEditorPerProjectUserSettings.ini` for persistence:
```ini
[/Script/LyraGame.LyraDeveloperSettings]
ExperienceOverride=(PrimaryAssetType="LyraExperienceDefinition",PrimaryAssetName="B_MyExperience")
```

### Packaged builds load B_LyraDefaultExperience on Mordecai maps

**Problem:** DevTestMap worked in PIE for months, but outside PIE (packaged build, standalone) the same map spawned Lyra's shooter pawn, HUD and input — none of the Mordecai systems. Nothing errors; the log just says `Identified experience LyraExperienceDefinition:B_LyraDefaultExperience (Source: Default)`.

**Root cause:** `AMordecaiGameMode::InitGame` forced `B_MordecaiArenaExperience` only inside `if (World->IsPlayInEditor())`, by writing `LyraDeveloperSettings::ExperienceOverride` — which Lyra itself only honors in PIE. DevTestMap's World Settings has no `DefaultGameplayExperience`. Outside PIE nothing named an experience, so Lyra's final fallback won. Lyra's precedence (highest first): URL option `?Experience=` → Developer Settings (**PIE only**) → `-Experience=` command line → World Settings `DefaultGameplayExperience` → `B_LyraDefaultExperience` (source `Default`). If an experience IS named but is not scanned/cooked, you get `EXPERIENCE: Wanted to use ... but couldn't find it, falling back to the default` instead.

**Fix:** `AMordecaiGameMode` has `UPROPERTY FPrimaryAssetId DefaultExperience` (= `LyraExperienceDefinition:B_MordecaiArenaExperience`) and `static bool ShouldUseDefaultExperience(Options, CommandLine, bDeveloperOverrideApplies, bWorldSettingsHasExperience)`. `InitGame` appends `?Experience=<DefaultExperience name>` to `OptionsString` in ALL builds when no other source (URL option, PIE developer override, `-Experience=`, World Settings) names one — so `DefaultExperience` replaces only Lyra's `B_LyraDefaultExperience` fallback. Tests: `Mordecai.GameMode.DefaultExperience.*`.

**Rule:**
- DO NOT make gameplay setup depend on `World->IsPlayInEditor()`, `WITH_EDITOR`, `LyraDeveloperSettings`, or any other editor-only state. Anything set that way is PIE-only — a player never gets it.
- Every Mordecai map MUST resolve the Mordecai experience in a packaged build.
- Verify with `py Scripts/playtest_boot.py` (`--expect-experience`, default `B_MordecaiArenaExperience`). It reads the `Identified experience LyraExperienceDefinition:<name>` log line and fails, naming the experience, if a different one loads. PIE cannot catch this bug.

---

## Blueprint / C++ Subobject Issues

### New C++ default subobjects don't appear on existing Blueprints

**Problem:** Added `CreateDefaultSubobject<UMyComponent>()` to a C++ class, but Blueprints derived from it don't have the component.

**Root cause:** Blueprint CDOs are serialized at creation time. When a new default subobject is added to the parent C++ class later, the Blueprint's serialized CDO doesn't include it. Recompiling the Blueprint doesn't always pick it up.

**Fix options:**
1. **Point PawnData/references at the C++ class** instead of the Blueprint (the C++ CDO always has the component)
2. **Recreate the Blueprint** from the C++ class (nuclear but reliable)
3. For GameFeature-style injection, add the component via `GameFeatureAction_AddComponents` on the Experience instead of the C++ constructor

**Counterexample (issue #19, 2026-10-28): it can just work, so verify instead of assuming.** `AMordecaiEnemyCharacter` gained a `BodyMesh` (`CreateDefaultSubobject<UStaticMeshComponent>`) long after `BP_MordecaiEnemy_Frontliner` was created. After the C++ rebuild the BP and its three placed instances all had it. Python set the mesh on the BP's inherited component template, and it persisted:
- `unreal.get_default_object(bp_class).get_editor_property('body_mesh').set_editor_property('static_mesh', ...)` (also `override_materials`, `relative_scale3d`, `relative_location`).
- `unreal.BlueprintEditorLibrary.compile_blueprint(bp)`, then `EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)`.
- It survived an editor restart, and the placed actors (no `BodyMesh` data of their own) took it with no level save. Proof: `Scripts/verify_pie_enemies.py` on a fresh editor, and the name `BodyMesh` absent from DevTestMap's `.umap` but present in the BP's `.uasset`. See `Scripts/us085_configure_frontliner.py`.

### BP assets referencing classes in the wrong module won't load

**Problem:** `Failed to load Class /Script/MordecaiCoreRuntime.MordecaiCameraMode_Diorama as Parent for BlueprintGeneratedClass`

**Root cause:** A Blueprint was created when a C++ class lived in module A, then the class was moved to module B. The Blueprint's serialized parent class path still points to module A.

**Fix:** Recreate the Blueprint, or bypass it entirely by referencing the C++ class directly (e.g. set `PawnData.DefaultCameraMode` to the C++ class rather than the broken Blueprint wrapper).

---

## Lyra Pawn / Camera Pipeline

### LyraHeroComponent is required for camera mode and input

**Problem:** Character spawns but has default free-rotation camera instead of the PawnData's configured camera mode. Input from PawnData's InputConfig doesn't work.

**Root cause:** The `LyraHeroComponent` is what binds `DetermineCameraModeDelegate` on `LyraCameraComponent` and initializes input from `PawnData->InputConfig`. Without it, the camera falls back to default behavior. In Lyra's stock setup, this component is injected via `GameFeatureAction_AddComponents` in the Experience — it's NOT on `ALyraCharacter` by default.

**Fix:** Either:
1. Add `ULyraHeroComponent` as a default subobject on your character class
2. Or add a `GameFeatureAction_AddComponents` action to your Experience that injects it

### PawnData drives pawn class and camera, not GameMode::DefaultPawnClass

The `DefaultPawnClass` on the GameMode is a fallback. In practice, Lyra resolves the pawn class from:
1. `PlayerState->PawnData` (per-player override)
2. `Experience->DefaultPawnData->PawnClass` (normal path)
3. `GameMode::DefaultPawnClass` (last resort)

Camera mode comes from `PawnData->DefaultCameraMode`, read by `LyraHeroComponent::DetermineCameraMode()`.

### A UTextRenderComponent faces local +X and its text runs along local −Y: a hand-picked rotation turned the pickup labels 90° (issues #30, #38)

**Problem:** The pickup name labels (`AMordecaiItemPickup::NameLabel`) read up the screen in every packaged screenshot since Phase 1. Nothing caught it: the bridge did not report TextRender components (B1), and no test knew which way a TextRender faces.

**Root cause:** A TextRender lays its glyphs out at local (0, −x, −y) (engine `TextRenderComponent.cpp`, `FTextRenderSceneProxy` vertex build): its readable face is local +X, its text runs along local −Y and its up is local +Z. The label had a fixed relative rotation (45, 90, 0), commented "camera looks down from the south". The Mordecai camera (`UMordecaiCameraMode_Diorama`, the C++ class from `PawnData_Mordecai`; `BP_CameraMode_Diorama` cannot load, entry above) is at (PitchAngle −50, yaw 0): it looks along +X, so screen right is +Y and screen up is roughly +X. With yaw 90 the text ran along world +X, straight up the screen.

**Fix:** A billboard. For a camera at rotation R, the label's world rotation is `FRotationMatrix::MakeFromXZ(-ViewForward, ViewUp).Rotator()` (X = the camera's backward vector, Z = its up, so −Y = its right); for the diorama that is (50, 180, 0). `AMordecaiItemPickup`:
- `NameLabel->SetUsingAbsoluteRotation(true)`, so the actor's rotation never turns it; with absolute rotation, `SetRelativeRotation` is the world rotation and returns early when unchanged (cheaper than `SetWorldRotation`).
- Ticks in `TG_PostUpdateWork` (cameras update between `TG_PostPhysics` and `TG_PostUpdateWork`, `LevelTick.cpp`; any earlier group is a frame late), with `bAllowTickOnDedicatedServer = false`.
- Takes the camera of the first LOCAL player controller (`IsLocalController()`), never `GetFirstPlayerController()`, which can be a remote player's on a listen server. A camera manager with `GetCameraCacheTime() <= 0` has never updated: no view yet, leave the label alone.

**Testing it:**
- Compare axis vectors, not rotator components (yaw comes back as 180 or −180).
- In a test world without a net driver a player controller is local only when it has a `ULocalPlayer` (`APlayerController::IsLocalController`): set `PC->Player = NewObject<ULocalPlayer>(...)`, or a "find the local camera" path silently finds nothing.
- `APlayerController::PostInitializeComponents` spawns the camera manager once the world ran `InitializeActorsForPlay`. Make its view "known" with `World->TimeSeconds = 1; PC->PlayerCameraManager->FillCameraCache(View)` (public; `SetCameraCachePOV` does not stamp the time). See `Mordecai.Items.ItemPickup.NameLabelFollowsTheLocalCamera`.
- The bridge reports `actors[].text_labels[].facing` (face · −camera forward) and `upright` (text direction · camera right). A readable label reads 1.0 on both; the old rotation read 0.542 and 0.000. A screenshot alone let this ship for weeks.

---

## Ability Sets

### Ability set entries with broken class references log errors but don't crash

**Problem:** `GrantedGameplayAbilities[0] on ability set [AS_MordecaiCombat] is not valid`

**Root cause:** The ability set references Blueprint ability classes that can't load (typically because their parent C++ class moved modules). The entries become null but the set still processes.

**Fix:** Clear or rebuild the broken entries:
```python
ab = unreal.load_asset('/MordecaiCore/System/AbilitySets/AS_MordecaiCombat')
ab.set_editor_property('granted_gameplay_abilities', [])
unreal.EditorAssetLibrary.save_asset('/MordecaiCore/System/AbilitySets/AS_MordecaiCombat')
```
Then repopulate with valid C++ or Blueprint ability classes.

### A timer an ability sets dies with the ability: Blink's invulnerability never ended (N19, US-101)

**Problem:** after a Blink, `Mordecai.State.Invulnerable` stayed on the player for the rest of the session. Nothing read the tag before issue #53, so nobody noticed. Once US-101 made damage honor it, one Blink would have meant a permanently invulnerable player.

**Root cause:** `UGameplayAbility::EndAbility` calls `GetWorld()->GetTimerManager().ClearAllTimersForObject(this)` (cvar `AbilitySystem.ClearAbilityTimers`, default 1; engine `GameplayAbility.cpp:832-834`). Blink added the tag as a loose tag and set a timer bound to the ability to remove it after `BuffDuration` (0.3 s). Its recovery (0.2 s) ended the ability first, which erased the timer. The unit test never activated the ability, and its helper used Buff 0.2 < Recovery 0.3, which would not have reproduced the bug anyway.

**Fix:** anything that must outlive the ability goes in a HasDuration GameplayEffect. For a timed tag, `UTargetTagsGameplayEffectComponent` grants it and GAS removes it when the effect expires, whatever the ability's lifetime (`UMordecaiGA_Blink::ApplyInvulnerability`; Stone Skin and the spell cooldown use the same pattern). Never hang a tag's removal on an ability-owned timer that can outlive `EndAbility`. Test it by activating the real ability with its real timing (`Mordecai.Recovery.Blink.InvulnerabilityExpires`).

---

## Python Editor Scripting Gotchas

### Docstrings with backslashes cause SyntaxError in exec()

**Problem:** `SyntaxError: (unicode error) 'unicodeescape' codec can't decode bytes`

**Root cause:** When running `exec(open(r'path').read())` in the Editor Python console, triple-quoted docstrings containing `\U` (from Windows paths like `\Users`) are interpreted as unicode escapes.

**Fix:** Use `#` comments instead of docstrings in scripts meant for `exec()`, or ensure all paths in docstrings use forward slashes.

### `unreal.Rotator(a, b, c)` is (roll, pitch, yaw), not C++'s (pitch, yaw, roll)

**Problem:** `Scripts/us054_04_setup_arena.py` spawns DevTestMap's sun with `unreal.Rotator(-50, 30, 0)`, meant as pitch -50, yaw 30. The sun got roll -50, pitch 30, yaw 0. Nothing errors; the light just points another way.

**Root cause:** The Python constructor is FRotator's native make function, `UKismetMathLibrary::MakeRotator(Roll, Pitch, Yaw)` (`HasNativeMake` in `NoExportTypes.h`), so its positional order is `Rotator(roll, pitch, yaw)`, unlike `FRotator(Pitch, Yaw, Roll)` in C++.

**Fix:** Always pass keywords: `unreal.Rotator(pitch=-50.0, yaw=30.0, roll=0.0)` (as `Scripts/us100_02_create_test_maps.py` does). DevTestMap's sun was left as is (DevTestMap is not modified by US-100).

### EditDefaultsOnly properties can't be set via Python on instances

**Problem:** `Property 'X' for attribute 'x' on 'Y' cannot be edited on instances`

**Root cause:** UE5 Python enforces `EditDefaultsOnly` restrictions. World Settings actors in levels are considered instances.

**Fix:** Set the property on the CDO via `unreal.get_default_object(ClassName)`, or find an alternative property/config that achieves the same goal (e.g. `LyraDeveloperSettings.ExperienceOverride` instead of `WorldSettings.DefaultGameplayExperience` — but that one is PIE-only; see "Packaged builds load B_LyraDefaultExperience on Mordecai maps"). A CDO write does not fix placed actors that already override the property: read the instances, and see the next entry.

### A placed actor can override its Blueprint's EditDefaultsOnly value, invisibly (N13, issue #18)

**Problem:** The packaged Frontliners had 100/100 health. Their Blueprint's CDO had `DefaultMaxHealth` 200 (AC-054.2), saved and committed, and every script that checked it read 200. The first guess, "the BP edit was not saved" (like N10), was wrong.

**Root cause:** DevTestMap saved `DefaultMaxHealth` 100 on each placed Frontliner, an instance override. A level saves every property in which a placed actor differs from its archetype, the Blueprint CDO. The placed actors never received the CDO writes of the script that set 200: in the map's first commit they also held the native `AIControllerClass` that the same script had set on the CDO. That one was later repaired on the instances, because it is EditAnywhere. `EditDefaultsOnly` hides the property on placed actors in the Details panel and blocks Python writes there, so the stale value can't be seen in the editor UI and can't be written directly on the instance. Reading the CDO says nothing about the placed actors.

**Diagnose:**
- Read the instances, not the CDO: `get_editor_property` works on placed actors. Only writes are refused.
- Or offline: a property name in a `.umap`'s name table means some actor in it serializes that property. DevTestMap (before the fix) had `DefaultMaxHealth` and nothing else of the enemy's.

**Fix (Python, no re-placing):** A Python write to a template (a CDO) also writes every loaded instance that holds the template's current value (`PyWrapperObject.cpp` -> `PropertyAccessUtil::GetArchetypeInstancesInheritingPropertyValue`, whatever the notify mode). So:
1. Set the CDO to the stale value: now every placed actor matches it.
2. Set the CDO back: they all follow, and equal their archetype again.
3. `actor.modify()` each actor first (the propagated write does not dirty the level), then `save_current_level()`.

Use `notify_mode=unreal.PropertyAccessChangeNotifyMode.NEVER` on the CDO writes and the Blueprint package stays clean. See `Scripts/us085_configure_frontliner.py`.

**Guard:** `AMordecaiEnemyCharacter::ValidateContent` logs a `LogMordecaiEnemy` error when an enemy's base stats differ from its class's, so the next one shows in every playtest's `game.log`.

### `MaterialEditingLibrary.set_material_instance_vector_parameter_value` always returns False

**Problem:** A script that checked the result raised "BasicShapeMaterial has no 'Color' parameter", but the parameter exists (`get_vector_parameter_names` lists it), and the value had been set.

**Root cause:** UE 5.7's `UMaterialEditingLibrary::SetMaterialInstanceVectorParameterValue` declares `bool bResult = false`, sets the value, and returns `bResult` without ever assigning it. `place_test_pickups.py` never noticed because it ignores the result.

**Fix:** Ignore the bool. Read the value back with `get_material_instance_vector_parameter_value` and compare (see `Scripts/us085_configure_frontliner.py`).

### Texture sample parameters need valid defaults before a material is cooked

**Problem:** A Python-created master material and its instances look valid in the editor, but a
packaged map logs `Loading a material resource None with an invalid ShaderMap` and
`Tried to access an uncooked shader map ID in a cooked application`. Unreal then warns that it
cannot compile the material with cooked content and renders the default material.

**Root cause:** `MaterialExpressionTextureSampleParameter2D` nodes had parameter names and the
material instances supplied overrides, but the master expressions themselves had no `texture`.
The editor can tolerate that while editing; the cook cannot produce a valid shader map for the
master without a type-compatible default texture.

**Fix:** Assign and read back a valid default texture on every texture-sample parameter expression
before `MaterialEditingLibrary.recompile_material()` and saving the master. Use a normal map for a
`SAMPLERTYPE_NORMAL` node and a linear masks-compressed texture (for example
`/Engine/MaterialTemplates/LayerBlends/T_DefaultMaskTexture`) for `SAMPLERTYPE_MASKS`; the generic
`/Engine/EngineResources/DefaultTexture` is Color/sRGB and makes a Masks node fail compilation.
Remove obsolete named texture parameters rather than merely dropping their instance overrides;
validate the saved material's named parameter set as well as every sampler/default pairing. Package
and boot the map, then require that its log contains no `LogMaterial: Error` lines; an editor
compile or material-instance readback alone does not prove the cooked shader exists.

### UInputModifier subobjects created via Python don't serialize

**Problem:** `UInputModifierSwizzleAxis`, `UInputModifierNegate`, `UInputModifierDeadZone` objects created in Python and added to `EnhancedActionKeyMapping.Modifiers` array save as NULL references in the .uasset. The key mappings persist (action + key name survive) but all modifiers are lost on reload.

**Root cause:** UE Python API creates the modifier UObjects but they don't get proper outer/ownership setup required for asset serialization. `EditorAssetLibrary.save_asset()` writes the IMC but the modifier sub-objects are garbage collected or not serialized into the package.

**Fix:** Create input mapping contexts with modifiers **entirely in C++** using `UInputMappingContext::MapKey()` and `NewObject<UInputModifierSwizzleAxis>(IMC)`. This creates proper ownership chains that work at runtime:
```cpp
UInputMappingContext* IMC = NewObject<UInputMappingContext>(this, TEXT("MyIMC_Runtime"));
FEnhancedActionKeyMapping& W = IMC->MapKey(MoveAction, FKey(TEXT("W")));
UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(IMC);
Swizzle->Order = EInputAxisSwizzle::YXZ;
W.Modifiers.Add(Swizzle);
Subsystem->AddMappingContext(IMC, 1);
```
This is a runtime-only IMC (not saved to disk) but it's created in C++ code so it persists across editor restarts via recompilation. For WASD movement with a 2D axis `IA_Move` action, you MUST have Swizzle modifiers on W/S keys — without them, all keys produce input on the X axis and forward/backward movement won't work.

### Python-set config values (LyraDeveloperSettings) don't persist across editor restarts

> **SUPERSEDED for experience selection.** The `IsPlayInEditor()`-gated `InitGame` below is exactly what made packaged builds load `B_LyraDefaultExperience`. DO NOT copy it to choose a map's experience — use the all-builds fix in "Packaged builds load B_LyraDefaultExperience on Mordecai maps". The persistence lesson itself still stands.

**Problem:** Setting `LyraDeveloperSettings.ExperienceOverride` via Python works for the current session but reverts on editor restart. Writing to `DefaultEditorPerProjectUserSettings.ini` also doesn't take effect.

**Root cause:** `ULyraDeveloperSettings` uses `config=EditorPerProjectUserSettings` which has a complex config hierarchy. The editor's saved config in `Saved/Config/WindowsEditor/EditorPerProjectUserSettings.ini` overrides the `Default` version, and the editor may overwrite manual edits on startup.

**Fix:** Set the value in **C++ code** instead of config files. Override `GameMode::InitGame()` to set it before the base class processes it:
```cpp
void AMordecaiGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    if (GetWorld() && GetWorld()->IsPlayInEditor())
    {
        ULyraDeveloperSettings* Settings = GetMutableDefault<ULyraDeveloperSettings>();
        if (Settings && !Settings->ExperienceOverride.IsValid())
        {
            Settings->ExperienceOverride = FPrimaryAssetId(
                FPrimaryAssetType(TEXT("LyraExperienceDefinition")),
                FName(TEXT("B_MyExperience")));
        }
    }
    Super::InitGame(MapName, Options, ErrorMessage);
}
```

### Python-set PawnData properties (DefaultCameraMode, InputConfig) don't persist

**Problem:** Setting `PawnData.DefaultCameraMode` or `PawnData.InputConfig` via Python and calling `EditorAssetLibrary.save_asset()` appears to work, but reverts on editor restart.

**Root cause:** The `save_asset` call may not properly dirty the asset for class/soft-class reference properties, or the saved value gets overwritten by other editor processes.

**Fix:** Bypass PawnData asset properties entirely with C++ overrides:
- **Camera:** Rebind `LyraCameraComponent::DetermineCameraModeDelegate` in `BeginPlay` to return your camera mode class directly
- **Input:** Create a programmatic `UInputMappingContext` and bind actions in `SetupPlayerInputComponent` (see "UInputModifier subobjects" entry above)

### Python-created content that is never saved and committed does not exist

**Problem:** US-079 ("playable inventory arena") landed C++, tests and asset scripts (`Scripts/create_test_pickups.py`, `Scripts/place_test_pickups.py`), but its commits contained ZERO `.uasset`/`.umap` files. DevTestMap had nothing to pick up; the newest MordecaiCore asset on disk predated the story. The feature existed only as C++.

**Root cause:** The scripts contain `save_asset` / `save_current_level` calls but were never successfully run to completion, and nobody checked that files appeared on disk or in git. PIE smoke tests ran against whatever was in editor memory, so they passed anyway. `.uasset`/`.umap` are Git LFS files: if they are not committed, no other machine, cook, or packaged build ever sees them.

**Fix:**
- Every asset-creating editor script MUST save what it creates (`unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)`; `save_current_level()` for map edits), then reload from disk and print what it finds. Treat a script that did not print its verification as not run.
- After running it, confirm the files exist on disk (`git status`). Commit the resulting `.uasset`/`.umap` in the SAME branch/PR as the C++ and the script.
- Run `py Scripts/check_content_committed.py` before calling a story done (`--base REF`, default `origin/main`; `--json` for machine output). Exit 1 = FAIL: either asset files are saved on disk but not committed, or the branch adds/modifies an asset-writing script under `Scripts/` with zero `.uasset`/`.umap` changes. Exit 2 = git error / bad ref.
- Put `[no-content]` in a commit message only when the script change genuinely should change no assets (e.g. a refactor of a script whose output is unchanged), and say why in the commit body. It exempts a script only if EVERY commit in the range that touched it carries the tag and it has no uncommitted changes. Never use it to get past a missing asset.

---

## Lyra Input System

### LyraHeroComponent::InitializePlayerInput gates ALL input on PawnData->InputConfig

**Problem:** `DefaultInputMappings` on HeroComponent adds the IMC to Enhanced Input, but no native actions (Move, Look) get bound. The character has the IMC active but WASD doesn't move.

**Root cause:** In `LyraHeroComponent::InitializePlayerInput()`, the entire input binding block — including both `DefaultInputMappings` IMC registration AND `BindNativeAction` calls — is gated inside `if (const ULyraInputConfig* InputConfig = PawnData->InputConfig)`. If `InputConfig` is null (e.g. not persisted on the PawnData asset), the block is skipped entirely and no native actions are bound.

**Fix:** Bind input actions in your own code (e.g. `SetupPlayerInputComponent` override on the character) as a fallback:
```cpp
void AMordecaiCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    if (HeroComponent)
    {
        HeroComponent->EnsureMordecaiInputBound(Cast<APlayerController>(GetController()));
    }
}
```
Where `EnsureMordecaiInputBound` creates a programmatic IMC and calls `EIC->BindAction()` directly.

### DefaultInputMappings on HeroComponent is protected — use a subclass

**Problem:** Can't set `ULyraHeroComponent::DefaultInputMappings` from the character constructor because it's `protected`.

**Root cause:** Standard C++ access control. The array is `UPROPERTY(EditAnywhere)` but `protected`.

**Fix:** Create a subclass (e.g. `UMordecaiHeroComponent : public ULyraHeroComponent`) that sets `DefaultInputMappings` in its constructor. Use `TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(...))` for the `InputMapping` field — NOT `ConstructorHelpers::FObjectFinder` — because GameFeature plugin content isn't mounted at CDO construction time.

### ConstructorHelpers::FObjectFinder fails for GameFeature plugin assets

**Problem:** `ConstructorHelpers::FObjectFinder<UInputMappingContext>(TEXT("/MordecaiCore/Input/IMC_Mordecai"))` silently fails (returns null).

**Root cause:** `ConstructorHelpers` runs during CDO construction, which happens at module load time. GameFeature plugins mount their content directories LATER during engine init. At CDO construction time, `/MordecaiCore/` doesn't exist yet.

**Fix:** Use `TSoftObjectPtr` or `FSoftObjectPath` instead:
```cpp
MordecaiMapping.InputMapping = TSoftObjectPtr<UInputMappingContext>(
    FSoftObjectPath(TEXT("/MordecaiCore/Input/IMC_Mordecai.IMC_Mordecai")));
```
The soft reference stores the path and resolves it later when `LoadSynchronous()` is called at runtime, by which point the GameFeature is active.

### Invalid FKey names fail silently: Mordecai's gamepad sticks were never bound

**Problem:** Gamepad move, gamepad look and L3 sprint can never work in Mordecai, and nothing reports it. The agent bridge's `axis` command on `Gamepad_LeftX`/`Gamepad_LeftY` moves nothing, so `walk_to` uses WASD. Found while mapping Phase 2.

**Root cause:** `UMordecaiHeroComponent::BuildAndBindRuntimeInput` (called from `EnsureMordecaiInputBound`) maps `FKey(TEXT("Gamepad_LeftStick2D"))` (`MordecaiHeroComponent.cpp:167`), `FKey(TEXT("Gamepad_RightStick2D"))` (`:180`) and `FKey(TEXT("Gamepad_LeftThumbstickButton"))` (`:197`). None of these keys exist. The engine names are `Gamepad_Left2D`, `Gamepad_Right2D` and `Gamepad_LeftThumbstick` (`Engine/Source/Runtime/InputCore/Private/InputCoreTypes.cpp:169,172,178`), and no key redirect maps the wrong names. `FKey(TEXT("..."))` accepts any string and `MapKey` accepts the result, so the mapping exists but never matches an event: no error, no warning.

**Fix:** Use the `EKeys::` constants (`EKeys::Gamepad_Left2D`, …) instead of string names. Where a key must come from a string, check it with `FKey::IsValid()` and log or fail loudly (a headless test over the mapping list catches typos). The bridge resolves key names the same way and rejects unknown ones with `bad_key` (`MordecaiAgentBridgeProtocolTests.cpp:410` asserts the broken stick name is not a key).

**Evidence:** the files and lines above; `Specs/agent_bridge_v1.md` §5 and §9.

### Lyra binds the InputConfig's native tags for you: a wrong pairing in content silently rebinds a Mordecai key

**Problem:** Every Left Shift press crouched the player (`Status.Crouching`, walk speed capped at 300 cm/s, jumping refused) although no Mordecai code mentions crouch. It would have broken the sprint and jump playtests once those were bound (N23, US-083).

**Root cause:** `ULyraHeroComponent::InitializePlayerInput` binds `InputTag_Move`, `Look_Mouse`, `Look_Stick`, `Crouch` and `AutoRun` from `PawnData->InputConfig` onto the pawn's input component (`LyraHeroComponent.cpp:285-289`). The arena's `InputData_Mordecai` pairs `IA_Mordecai_Sprint` with `InputTag.Crouch`, and `MordecaiIMC_Runtime` maps Left Shift to that action, so Lyra's `Input_Crouch` -> `ToggleCrouch` fired on Triggered, every frame the key was held (the end state depended on the frame count).

**Fix:** `UMordecaiHeroComponent` overrides `InitializePlayerInput`: after `Super`, `RemoveNativeBindingsForTag` removes the bindings of the config's crouch action to this component (`GetActionEventBindings` + `RemoveBindingByHandle`; collect the handles first). The content entry is still wrong (an EDITOR fix). When a Mordecai key does something unexplained, read the PawnData's `InputConfig` pairs first: Lyra binds them whether or not Mordecai code uses them.

### Light and heavy attacks on one button, and parry on the same button while blocking (Enhanced Input)

Findings from the engine source while binding US-083 (`EnhancedPlayerInput.cpp`, `InputTriggers.cpp`, `EnhancedInputSubsystemInterface.cpp`):
- Put triggers on the **mappings** (`FEnhancedActionKeyMapping::Triggers`, `NewObject<...>(IMC)` right after each `MapKey`; the next `MapKey` invalidates the returned reference), never on the shared IA assets: action-level triggers are copied once per player and edits to an asset are shared state.
- Two actions on one key in one context both fire. **Tap(T)** fires Triggered on the release when held < T; **Hold(T)** at T while held; **HoldAndRelease(T)** on the release when held >= T. Tap and Hold use the same accumulator, so equal thresholds split every press exactly. HoldAndRelease also counts the release frame's delta, so with Tap(T) both can fire on a release right at T: bind the light action first so it activates first and the heavy one is refused (`State.Attacking`). Both report Started on every press: bind Triggered, never Started.
- **Chords:** a mapping with `UInputTriggerChordAction{ChordAction = Block}` is Triggered only while Block is Triggered (not Ongoing), so Block's trigger must sit on Block's mapping in the same (or a higher-priority) context. The engine injects a `UInputTriggerChordBlocker` into the later mappings of the same key, which blocks them only on frames the chorded action is Triggered. Add `UInputTriggerPressed` to the chord mapping so only a fresh press counts (else a held button plus a later block parries). Then the chord is Ongoing while held and ends in Canceled: bind the release on Canceled too.
- A trigger-less Boolean mapping fires Triggered every held frame: bind toggles (sprint) and one-shot actions on Started, or give the mapping a `UInputTriggerPressed`.
- A mouse button pressed and released inside one frame is invisible to Enhanced Input (only button-axis keys get the `KeysPressedThisTick` rescue). The agent bridge holds clicks for at least a frame.

---

## Python Remote Execution

### Remote execution doesn't respond on Windows (multicast on loopback)

**Problem:** `check_editor.py` pings `239.0.0.1:6766` but never gets a pong, even though `netstat` shows the port is bound.

**Root cause:** UE5's default `RemoteExecutionMulticastBindAddress` is `127.0.0.1`. Windows has poor multicast support on the loopback interface — multicast packets sent from external scripts don't get delivered to a loopback-bound listener.

**Fix:** Add to `Config/DefaultEngine.ini`:
```ini
[/Script/PythonScriptPlugin.PythonScriptPluginSettings]
bRemoteExecution=True
RemoteExecutionMulticastBindAddress=0.0.0.0
```
This binds the multicast listener to all interfaces, allowing external Python scripts to communicate. Requires editor restart.

### Remote execution multicast is intermittent on Windows with multiple NICs

**Problem:** `ue_remote_exec.py` works on the first editor launch but fails after closing and relaunching the editor. `netstat` confirms port 6766 is bound. Multicast pings arrive (visible on Hyper-V adapter 172.31.112.1) but no pong comes back.

**Root cause:** On Windows with Hyper-V or WSL virtual adapters, multicast routing is non-deterministic. The OS may route multicast packets through a virtual adapter that the editor's multicast group membership doesn't cover. The bind address is `0.0.0.0` but the actual multicast join may only happen on one interface.

**Workaround:** If remote exec stops working, try:
1. Close and relaunch the editor (sometimes fixes routing)
2. Disable Hyper-V/WSL virtual adapters temporarily
3. Use the editor's built-in Python console (`Window > Developer Tools > Output Log > Cmd: Python`) to run smoke test scripts directly
4. If running smoke tests, paste the script content directly into the Python console

Since US-100, `ue_remote_exec.py` handles several adapters itself (next entry), so try it before these workarounds.

### `ue_remote_exec.py` found the editor and then failed with WinError 10038, or never got a pong, on a multi-adapter machine (US-100)

**Problem:** Remote exec failed while the editor was up and answering:
- `OSError: [WinError 10038] An operation was attempted on something that is not a socket` right after discovery succeeded.
- Or "No UE editor found via multicast ping" while the editor was running and idle.

**Root cause:**
- The old fallback discovery closed the default send and receive sockets before trying each interface, then `execute()` sent `open_connection` on the send socket it had already closed: WinError 10038.
- With several adapters (Hyper-V, WSL, Docker), the editor may answer only a ping sent out of loopback, while its pong arrives on another adapter. A receive socket that joined the group on one interface never sees it, and a late pong cannot be tied to the interface whose ping caused it.

**Fix (in `Scripts/ue_remote_exec.py`, shared by `check_editor.py`):**
- The receive socket joins the multicast group on every local interface (`0.0.0.0`, loopback and each local address).
- The ping goes out of each interface in turn, and every send socket stays open.
- `open_connection` and `close_connection` go out of all of them (`broadcast()`). The editor ignores an `open_connection` for a node and endpoint it is already connected to, and a `close_connection` after the first, so the copies are harmless.

### Relative paths and `--file` fail for scripts sent to an editor you launched yourself

**Problem:**
- `py Scripts/ue_remote_exec.py "exec(open(r'Scripts/x.py').read())"` raised `FileNotFoundError` against an editor started with `Start-Process` (the CLAUDE.md launch command).
- `--file Scripts/x.py` failed with `Could not load Python file '<engine>/Binaries/Win64/""<the docstring>'`.

**Root cause:**
- The editor's working directory is `Engine/Binaries/Win64`, not the project root.
- `--file` sends the file's text in UE's `ExecuteFile` mode, which takes the first token as a file path. A script that opens with a docstring hands it the quoted docstring as the "path".

**Fix:** Send `exec(open(r'<absolute path>').read())`, e.g. `py Scripts/ue_remote_exec.py "exec(open(r'C:\Users\jeffd\Documents\Gamedev\ProjectMordecai\Scripts\us085_configure_frontliner.py').read())"`.

### Git Bash rewrites `/MordecaiCore/...` arguments into Windows paths

**Problem:** `py Scripts/run_pie_verify.py --map /MordecaiCore/Game/Maps/MovementTestMap`, run from Git Bash, failed with `MAP_FAILED: could not load C:/Program Files/Git/MordecaiCore/Game/Maps/MovementTestMap` (`LevelEditorSubsystem: Error: LoadLevel ... contains invalid characters`).

**Root cause:** MSYS path conversion: Git Bash turns any argument that looks like an absolute POSIX path into a Windows path under its install directory before the program sees it. UE package paths (`/MordecaiCore/...`, `/Game/...`, `/Script/...`) look like POSIX paths. The same happens to `playtest_boot.py --map`, `agent_bridge.py launch --map` and any script that takes a package path.

**Fix:** Pass package paths from PowerShell, or prefix the Git Bash command with `MSYS_NO_PATHCONV=1` (`MSYS_NO_PATHCONV=1 py Scripts/run_pie_verify.py --map /MordecaiCore/Game/Maps/MovementTestMap`). A path that reaches a script as `C:/Program Files/Git/...` is this bug, not a missing map.

**Evidence:** `Saved/Logs/ProjectMordecai-backup-2026.10.29-13.29.17.log` (13.28.58).

---

## UMG Widget Blueprints

### Python-created Widget Blueprints are empty shells — no visual content

**Problem:** Widget Blueprints created via Python `WidgetBlueprintFactory` + `create_asset()` exist and load correctly, but the HUD is completely invisible at runtime. All `BindWidgetOptional` properties are null. Tests pass because they test static helpers, not the widget tree.

**Root cause:** `WidgetBlueprintFactory.create_asset()` only creates a Blueprint with the correct parent C++ class. It does NOT add any visual content to the UMG designer tree (no Canvas Panel, no ProgressBars, no TextBlocks). Since every visual element uses `BindWidgetOptional` (not `BindWidget`), there's no compile error — properties silently resolve to null, and all `if (Prop) { ... }` blocks are skipped.

**Fix:** Add `NativeOnInitialized()` overrides to each widget class that check `if (WidgetTree && !WidgetTree->RootWidget)` and call `BuildDefaultContent()` to programmatically create the visual tree using `WidgetTree->ConstructWidget<>()`. Manually assign the constructed widgets to the `BindWidgetOptional` UPROPERTY members. This fires after `Initialize()` but before `TakeWidget()/RebuildWidget()` builds the Slate tree, so the programmatic content is picked up.

**Key detail:** Local variables named `Slot` shadow `UWidget::Slot` and cause C4458 errors (treated as errors by UE5). Use names like `BarSlot` or `TextSlot` instead.

### WidgetTree->ConstructWidget works for UWidget, CreateWidget for UUserWidget

When building widget trees programmatically:
- Use `WidgetTree->ConstructWidget<T>()` for primitive UMG types: `UCanvasPanel`, `UProgressBar`, `UTextBlock`, `UHorizontalBox`, `UImage`
- Use `CreateWidget<T>(this)` for `UUserWidget` subclasses (they have their own WidgetTree)
- Child `UUserWidget` instances can be added to a parent's `UCanvasPanel` via `AddChildToCanvas()` — they render as nested widgets

### UCommonTextBlock::SetStyle overwrites a theme tint set before it (US-103)

**Problem:** Programmatic gallery text rendered black. It was barely visible on the Diorama teal
plate and completely disappeared on High Contrast's black plate, although the code had called
`SetColorAndOpacity(Colors.TextMuted)` and the packaged composite fonts were valid.

**Root cause:** `UCommonTextBlock::SetStyle` copies the style's complete text appearance, including
its default color. Calling `SetStyle` after `SetColorAndOpacity` silently replaced the active-theme
tint with the style's black default. A Diorama-only screenshot can hide this because black still
contrasts with teal; the paired High Contrast capture exposed it.

**Fix:** For a static programmatic fixture, read `Font` and `LineHeightPercentage` from the cooked
`UCommonTextStyle` CDO and apply those values to a plain `UTextBlock`, then apply the active-theme
color. Merely calling `SetColorAndOpacity` after `SetStyle` is insufficient: later CommonText
synchronization can copy the style color again. A shipping CommonText subclass that needs dynamic
theme overrides should reapply them from `SynchronizeProperties` after `Super`. Verify both themes
in the packaged gallery; do not infer High Contrast from a Diorama pass.

### CommonUI Menu input mode blocks every unbound key: a menu that closes through an Enhanced Input action can never be closed

**Problem:** The first Tier 4 run (`Saved/Playtests/20261020-144643-us079`) opened the Mordecai pause menu with a real I press, then tapped a real Escape: the menu was still open 3 s later (check `menu_closes_escape` FAIL, `commonui_input_mode='Menu'`, `game_input_allowed=False`; `bridge_03.png` still shows "Paused" and the inventory tab). Pressing I does not close it either. A player who opens the menu cannot close it. Tier 2 never noticed: `verify_pie_inventory.py` toggles the menu with a direct call (`toggle_pause_menu_to_tab`).

**Root cause:** `UMordecaiPauseMenuWidget` activates with `InputConfig = ELyraWidgetInputMode::Menu` (`MordecaiPauseMenuWidget.cpp:38`). In Menu mode the CommonUI action router returns `BlockGameInput` for every key without a UI action binding (`Engine/Plugins/Runtime/CommonUI/.../CommonUIActionRouterBase.cpp:647`), so the Enhanced Input `Pause`/`Inventory` actions that OPEN the menu never fire while it is open. And the widget is not a back handler (`bIsBackHandler` defaults to false, `CommonActivatableWidget.h:189`, and no Mordecai code sets it), so CommonUI's own back action (Escape, gamepad back) does nothing either.

**Fix:**
- A CommonUI menu must close itself through CommonUI, not through a gameplay input action: set `bIsBackHandler = true` so CommonUI's default back action deactivates it (→ `NativeOnDeactivated` → close), and register UI action bindings (`RegisterUIActionBinding`) for any other close key such as I — or use an input mode that lets those keys through (`GameAndMenu`).
- In this project the back action is the data-table one (CommonInput `bEnableEnhancedInputSupport` is off): `/Game/UI/B_CommonInputData` → `DT_UniversalActions` row `DefaultBack` = keyboard `Escape`, gamepad `Gamepad_FaceButton_Right` (checked by `Mordecai.UI.PauseMenu.DefaultBackActionIsEscape`). The binding is registered in `UCommonActivatableWidget::NativeConstruct`, so it exists only for back handlers.
- **Fixed** for the pause menu: `bIsBackHandler = true` in the `UMordecaiPauseMenuWidget` constructor (tests `Mordecai.UI.PauseMenu.IsCommonUIBackHandler`, `...BackActionDeactivationClosesMenu`). Real Escape closed the menu in `Saved/Playtests/20261020-192656-us079` (check `menu_closes_escape` PASS, `bridge_04.png` shows the arena and HUD again). I and LB/RB were fixed later with UI action bindings (US-095, next section).
- Prove it with a Tier 4 run that presses the key. Never close the menu by a direct call in a playtest: that hides exactly this bug.

**Evidence:** `Saved/Playtests/20261020-144643-us079/report.md` check 44 and `bridge_03.png` (bug); `Saved/Playtests/20261020-192656-us079/report.md` (fix); the files and lines above; `Specs/agent_bridge_v1.md` §9.

### Any other key in a CommonUI menu needs a tag-based UI action binding: native `UI.Action.*` tag + `DefaultInput.ini` entry + `RegisterUIActionBinding` once (US-095, issues #23 and #32)

**Problem:** In the open pause menu, LB/RB did not switch tabs (AC-069.4) and I did not close the menu. Same root cause as the section above: Menu input mode blocks every key without a UI action binding, so the Enhanced Input actions on those keys (spells, Inventory) never fire.

**Fix (no content asset needed):**
1. A native gameplay tag under `UI.Action` (`MordecaiGameplayTags::UIAction_PauseMenu_*` = `UI.Action.Mordecai.PauseMenu.*`). `FUIActionTag` only accepts tags under that root: `ConvertChecked` asserts on any other tag, and `TryConvert` returns an empty tag. So these tags cannot follow the `Mordecai.*` pattern.
2. A `+InputActions=(ActionTag=...,KeyMappings=((Key=...)))` line under `[/Script/CommonUI.CommonUIInputSettings]` in `Config/DefaultInput.ini`. That is config, not the binary `DT_UniversalActions`, so the story stays HEADLESS.
   - `FUIActionBinding::TryCreate` refuses a tag that has no entry, with an Error log.
   - It works with `bEnableEnhancedInputSupport` off.
   - A `HoldTime` > 0 turns the mapping into a hold action.
   - The router does not filter by input type, so one action can mix keyboard and gamepad keys.
   - `ActionOverrides` and `UIActionProcessingPriority` are never read in 5.7.
3. `RegisterUIActionBinding(FBindUIActionArgs(FUIActionTag::ConvertChecked(Tag), /*bDisplayInActionBar*/ false, Delegate))` **once, in `NativeOnInitialized`**. This is Lyra's `LyraHUDLayout` pattern.
   - The handles live as long as the pooled widget object. `UCommonUserWidget::OnWidgetRebuilt` re-attaches them on every reopen; `NativeDestruct` only detaches them.
   - Registering again in `NativeConstruct` is a duplicate: `TryCreate` refuses the same action, event, widget and user, with an Error log. The engine's back handler registers in `NativeConstruct` and unregisters in `NativeDestruct` instead. Use one pattern, never both.
4. **A close key that also acts in gameplay needs two bindings on its tag:** one `IE_Pressed` binding that arms the close, and one `IE_Released` binding (`KeyEvent = IE_Released`) that closes only if armed. Reset separate arm flags for I, Escape/Start and B in `NativeOnActivated` and `NativeOnDeactivated`; a lost key-up for one action must not let another action's release close the menu. `TryCreate`'s duplicate check includes the input event, so both bindings can coexist.
   - **Closing on the press** consumes only that press. Device repeats of a held key then reach the game once the menu is gone, as `IE_Repeat` in Game mode. `UPlayerInput` treats the first repeat after the menu's `FlushPressedKeys` as a fresh press. Escape/Start can reopen the menu; gamepad B can fire Dodge (its XInput repeat starts after about 0.2 s).
   - The engine's default back handler is registered in `UCommonActivatableWidget::NativeConstruct` and closes on press. Register the consuming Escape and B arm bindings in `NativeOnInitialized`, which runs earlier, so the router reaches them first and the engine handler never sees that press. A release-only B binding is too late: the widget has already deactivated and detached it.
   - **Closing on any key-up** would close the menu on the key-up of the press that opened it.

**Testing:**
- Tier 1 has no action router. The recovery env's `NewObject<ULocalPlayer>` never runs `PlayerAdded`, so it has no local-player subsystems, and `RegisterUIActionBinding` returns an invalid handle silently.
- Tests create the same bindings with `FUIActionBinding::TryCreate(Widget, Args, /*UserIndex*/ 0)`, which is public and needs no router on the tag path. They read `FindBinding(Handle)` (`ActionName`, `InputEvent`, `NormalMappings`, `bConsumesInput`), call `OnExecuteAction`, then `Unregister()` every handle. The registration map is static and survives across tests.
- Do not call `FUIActionBinding::ProcessNormalInput`. It is declared but defined nowhere, so the test fails to link. Emulate its matching rule instead (`Mordecai.Recovery.PauseMenu.*` in `MordecaiRecoveryPauseMenuInputTests.cpp`).
- The widget exposes the exact args it registers (`MakeUIActionBindingArgs`) and, for Tier 2, the registered names (`GetUIActionBindingNames`, read by `verify_pie_pause_menu.py` against PIE's live router).
- Acceptance still needs the Tier 4 key presses (`us069_pause_menu.py` `shoulder_switches_tab`, `shoulder_rb_switches_tab`, `i_closes`).

**Issue #178 fix:** I, Escape/Start and B now arm on press and close on their own release. The Tier 4 held-close checks keep each key down through its repeat delay and then watch one second for a reopen, Dodge tag, stamina spend or movement burst. The RED run on package `712e441e` proved the former B release-only binding leaked into Dodge: stamina fell from 100 to a sampled minimum of 85.75 and the pawn moved 500.1 cm while the menu stayed closed.

### CommonUI pools activatable widgets: a reopened menu is the same instance, and its content was unbound by NativeDestruct (issue #28, US-094)

**Problem:** In the packaged game, opening the inventory before any pickup showed "Inventory is empty." (correct). After closing it (Escape) and picking up six items, the second open still showed "Inventory is empty." and "No resources stored.". After a filter click it showed "--", the unbound placeholder. Every sweep from `8ea853b` to `f21525f` failed us079 `menu_rows`, `menu_ledger_rows`, `identify_button` and `filter_*`. Tier 2 never noticed, because `verify_pie_inventory.py` opened the menu only once.

**Root cause:** `UPrimaryGameLayout::PushWidgetToLayerStack` → `UCommonActivatableWidgetContainerBase::AddWidget` takes the widget from an `FUserWidgetPool`. A closed widget goes back to the pool, and the next push of the same class gets the SAME UObject back (`UserWidgetPool.h` `GetOrCreateInstance`).
- `NativeOnInitialized` runs once per UObject: on creation (`UUserWidget::Initialize`, guarded by `bInitialized`), never on a pooled reuse.
- On close, `ReleaseWidget` drops the widget's Slate tree. `ReleasedWidgets` holds it until the next core ticker tick (`CommonActivatableWidgetContainer.cpp`). Then `~SObjectWidget` → `ResetWidget` runs `NativeDestruct` on the widget AND on every child `UUserWidget` in its tree. `UMordecaiInventoryWidget::NativeDestruct` → `Unbind()`.
- On reopen, the Slate tree is rebuilt (`NativeConstruct` runs again), then the widget is activated (`NativeOnActivated`). Lyra forces every layer's transition duration to 0 (`PrimaryGameLayout.cpp` `RegisterLayer`), so this is synchronous, inside `PushWidgetToLayerStack`.
- The pause menu bound its tab only in `NativeOnInitialized` / `RebuildContentArea`. `SetActiveTab` keeps the content instance when the class is unchanged, so nothing rebound it. `Unbind()` keeps the caches and does not redraw, so the stale empty list stayed on screen until the next redraw drew "--".

**Fix:** Bind data sources in `NativeOnActivated` (every push, fresh or pooled), not only in `NativeOnInitialized`, and unbind in `NativeOnDeactivated`. `UMordecaiPauseMenuWidget::NativeOnActivated` rebinds the current tab to the CURRENT pawn before `Super`, and `NativeOnDeactivated` unbinds it. Both binders are rebind-safe (they unbind first), so a double bind never trips the duplicate-`AddDynamic` ensure.

**Testing it:**
- Tier 1, headless: build the real menu with a player context and `Initialize()` (`NewObject` + `SetPlayerContext` + `Initialize`, see `Tests/Recovery/MordecaiRecoveryInventoryMenuTests.cpp`). Then drive it as the stack does: `ActivateWidget` on push, `DeactivateWidget` on close, the same object on reopen. There is no Slate tree to release headless, so call the content's unbind yourself to stand in for `~SObjectWidget`; without that, every reopen assertion is a false green.
- Tier 2: one remote exec runs inside one editor frame, and the release happens on a later tick. A single-exec close and reopen can never reproduce this. See "One remote exec is one editor frame" below.
- Tier 4: `us079_inventory.py` opens the menu twice (`empty_state`, then `menu_opens_inventory`).

**Evidence:**
- Bug: `Saved/Playtests/20261028-091034-us079` (`bridge_03.png`, second open).
- Tier 1 red log: `Saved/TestLogs/tests-20261028-173042.log`.
- Fix on real input: `Saved/Playtests/20261028-195608-us079` (`menu_ledger_rows` PASS) and `20261028-195731-us079` (`filter_armor_empty` PASS).

### A pushed activatable widget leaves its input config on the viewport, and Slate ticks it through a pause (issue #7, US-086)

**Problem:** These two showed up in the review of the death screen, an overlay pushed onto `UI.Layer.Game` while the player is dead.
1. **The capture mode stays.** After the first death, the viewport's mouse capture mode stayed `CapturePermanently` for the rest of the session. The project default is `CapturePermanently_IncludingInitialMouseDown` (`Config/DefaultInput.ini`). With the plain mode, the click that refocuses the window only captures the mouse and never reaches the game, so it does not attack.
2. **The countdown runs through a pause.** The pause menu can open while the player is dead: Escape is bound on the controller, and `DisableInput` only removes the pawn's input. It pauses the world and the 3 s respawn timer, but the countdown kept counting down to blank.

**Root cause:**
1. The CommonUI action router applies the active root's `GetDesiredInputConfig()` to the viewport, including `SetMouseCaptureMode`. When the root deactivates and nothing else is active, it applies nothing back: no ActionDomainTable is configured here, and `HandleRootWidgetSlateReleased` only resets its stored config. `ULyraActivatableWidget::GameMouseCaptureMode` defaults to plain `CapturePermanently`, so the first `GameAndMenu` widget changes the session's capture mode for good.
2. A native `UUserWidget` always ticks (`UpdateCanTick`: no WidgetBPClass), on Slate's real-time delta. A world pause stops world timers but not widget ticks.

**Fix:**
1. A `GameAndMenu` Lyra widget sets `GameMouseCaptureMode = EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown` in its constructor, to match the viewport default. A Menu widget (`NoCapture`) leaves the same kind of residue; that is untested here.
2. A widget that mirrors a world timer skips its tick while `GetWorld()->IsPaused()`. `UMordecaiDeathScreenWidget::TickCountdown` does this.

**Testing a layer push headlessly** (`Tests/Recovery/MordecaiRecoveryDeathScreenTests.cpp`):
- The game's root layout comes from the UI policy per `UCommonLocalPlayer`, which a test world does not have.
  - `UPrimaryGameLayout::GetPrimaryGameLayout(APlayerController*)` is the only lookup that returns null safely there.
  - `GetPrimaryGameLayoutForPrimaryPlayer` dereferences a null GameInstance. `PushContentToLayer_ForPlayer` and the `ULocalPlayer*` overload `CastChecked<UCommonLocalPlayer>`.
- Push to a real stack instead: `Tests/Recovery/MordecaiRecoveryTestLayout.h` subclasses `UPrimaryGameLayout` (MinimalAPI, but it links) and calls the protected `RegisterLayer` with a `UCommonActivatableWidgetStack` built in its own WidgetTree. Make the layout with `NewObject` + `SetPlayerContext` + `Initialize`, so pooled widgets inherit a player context and run `NativeOnInitialized`.
- Headless the stack has no Slate switcher, so a pushed widget joins `GetWidgetList()` but is **never activated**. `DeactivateWidget()` on it does nothing. Remove it with `FindAndRemoveWidgetFromLayer`, which releases a widget that is not displayed and deactivates the displayed one in the game. A second push of the same class returns the pooled instance.
- `UWorld::AuthorityGameMode` cannot be set without a GameInstance, so the component takes a test game mode through a seam (`SetGameModeOverride`). `NewObject<AMordecaiGameMode>()` works for reading properties.
- `World->GetWorldSettings()->SetPauserPlayerState(PS)` makes `World->IsPaused()` true.

**Evidence:**
- Review findings and fixes: commit `892cb1d`.
- Red runs: `Saved/TestLogs/tests-20261030-112154.log`.
- Packaged: `Saved/Playtests/20261030-122609-us054combat` (`death_screen`, `death_screen_removed` PASS).

### A reparented persistent CommonUI HUD can inherit Menu input mode from its old activatable parent (PR #84, US-091)

**Problem:** After `WBP_CombatHUD` was reparented from `ULyraHUDLayout` to the persistent
`UMordecaiCombatHUDWidget` root, the packaged game showed the HUD but every gameplay input was
blocked. Weapon cycling and attacks failed even though their Enhanced Input mappings were present.

**Root cause:** Reparenting a Widget Blueprint does not guarantee that serialized inherited
properties reset to the new native parent's defaults. The reparented combat HUD retained a Menu
input configuration from its prior activatable parent. As the active leaf on `UI.Layer.Game`,
CommonUI applied that configuration and blocked gameplay input. Headless construction of the native
class did not reproduce the serialized Blueprint value.

**Fix:** A persistent gameplay HUD should state its input contract in native code instead of relying
on inherited or serialized Blueprint defaults. `UMordecaiCombatHUDWidget::GetDesiredInputConfig`
returns `ECommonInputMode::Game`; its Tier 1 test asserts that contract. Verify the real Blueprint
instance in a packaged Tier 4 run, because that is where stale serialized parent properties appear.

**Evidence:** PR #84 commit `d3410ea`; the subsequent fresh packaged US-078 run
`Saved/Playtests/20261104-185928-us078` passed weapon cycling and attacks.

### Deactivating a CommonUI stack root does not guarantee that its UMG tree stops drawing (PR #84, US-091)

**Problem:** A death screen pushed on top of the combat HUD in `UI.Layer.Game` was visible, but the
deactivated combat HUD and its weapon plate still drew underneath it in the packaged game.

**Root cause:** Stack activation and Slate visibility are separate concerns. The CommonUI stack
deactivated the previous root, but that root's UMG tree remained visible. Assuming
`NativeOnDeactivated` means "not painted" leaves persistent roots drawing below the top widget.

**Fix:** A persistent stack root that must disappear behind another widget explicitly sets itself
`Collapsed` in `NativeOnDeactivated`, then restores `SelfHitTestInvisible` in
`NativeOnActivated`. Rebind or refresh child state on activation so the restored HUD cannot show
stale values. Prove both transitions with a Tier 1 lifecycle test and packaged screenshots/state.

**Evidence:** PR #84 commit `3273068`; `Saved/Playtests/20261104-185741-us054combat`
`bridge_05.png` hides the HUD under the death screen and `bridge_06.png` restores it after respawn.

### CommonUI's analog cursor turns gamepad Accept into a mouse click before Enhanced Input (issue #85, US-119)

**Problem:** Space jumps through `IA_Mordecai_Jump`, but real Gamepad A
(`Gamepad_FaceButton_Bottom`) does not, even though both keys are present in the runtime mapping
context and the bridge sends a valid gamepad key event. The regression begins when the persistent
combat HUD uses `CapturePermanently_IncludingInitialMouseDown`.

**Root cause:** `FCommonAnalogCursor::IsRelevantInput` treats the virtual gamepad Accept key as
analog-cursor input whenever `CanReleaseMouseCapture()` is true. That capture mode makes the
condition true. `FAnalogCursor::HandleKeyDownEvent` then translates Gamepad A into a simulated
left-click and consumes it before Enhanced Input can trigger the shared jump action. A valid key
name and a correct mapping therefore do not prove the action sees the event.

**Fix:** Supply a project `UCommonUIActionRouterBase` whose analog cursor suppresses virtual-Accept
mouse simulation only while the router's active mode is `ECommonInputMode::Game`. Preserve the
normal CommonUI Accept behavior in `Menu` and `All`, and preserve the HUD capture mode so the first
mouse click still reaches gameplay. Test the policy at Tier 1, verify the live router/input mode at
Tier 2, and prove the actual gamepad key path in a packaged Tier 4 run.
CommonUI's base router steps aside automatically through `ShouldCreateSubsystem` when a subclass
exists, so the project router needs no config or explicit registration.

**Evidence:** `Saved/Playtests/20261110-190231-us083/report.md` check `jump_gamepad_a` PASS.

### A native loading screen builds its tree in `Initialize`: the manager's `CreateWidgetInstance(GameInstance)` does not guarantee a player context (issue #39)

**Problem:** From Phase 1 on, the packaged game showed Lyra's loading screen on every load: the LYRA logo, plus a debug line ("Keeping loading screen up for an additional 2.00 seconds..."). It went unfixed for 12 days because nothing looked at it:
- The scheduled `engine_NN.png` shots come `--settle` (6 s) after the experience loads, and the screen is gone about 2 s after. Only a Phase 1 run with `--settle 0` caught it (`Saved/Playtests/20261018-223717-boot/engine_01.png`).
- PIE does not hold the screen up at all.

**Root cause:** `Config/DefaultGame.ini` `CommonLoadingScreenSettings.LoadingScreenWidget` was Lyra's `W_LoadingScreen_Host`. The host shows `ULyraLoadingScreenSubsystem`'s content widget, or falls back to `W_LoadingScreen_DefaultContent` → `W_LyraLogo_LoadingScreen`.
- Only the front end's Blueprint macro `PrepareToEnterUserFacingExperience` sets that content widget, from the playlist's `LoadingScreenWidget`. Lyra's own playlists set it to the logo content, and `DA_Mordecai_Arena` sets nothing.
- A direct map launch never sets it at all.

**Fix:** a native `UMordecaiLoadingScreenWidget`, configured as `LoadingScreenWidget=/Script/LyraGame.MordecaiLoadingScreenWidget`.
- **Build the tree in `Initialize()`, not in `NativeOnInitialized()`.** `ULoadingScreenManager` creates the widget with `UUserWidget::CreateWidgetInstance(GameInstance)`. That call sets a player context only from `GetFirstGamePlayer()`, and `FLocalPlayerContext::IsValid` also needs that player's controller. Without a valid context, `UUserWidget::Initialize` skips `NativeOnInitialized`, and `RebuildWidget` returns an empty `SSpacer`: a blank screen.
  - In every packaged boot seen so far, the first show comes after `LoadMap` has spawned the player controller, with reason `Experience still loading` (`Saved/Playtests/20261030-122726-boot/game.log:993-994`). So the context is valid there, and `NativeOnInitialized` does run.
  - Nothing guarantees that. The manager also shows the screen for "Need at least one local player controller", for a null world or game state, and for pending travel. `Initialize()` works with or without a context.
  - The death screen's pattern (build in `NativeOnInitialized`) is right for widgets pushed for a player, and fragile for this one.
  - Tier 1 tests the no-context case: `Mordecai.UI.LoadingScreen.BuildsItsTreeWithoutAPlayer`.
- **A rebuild with the same names is invisible to identity checks.** `ConstructWidget` with a name that already exists in the tree replaces that object in place: same address, same widget count (`StaticAllocateObject`). To prove a tree is built once, change a widget's state, initialize again, and check the state survived (`Mordecai.UI.LoadingScreen.BuildsItsTreeOnce`).
- **Opaque background.** The manager turns world rendering back on during its 2 s hold (`LoadingScreenManager.cpp`), so anything translucent shows the world.
- **No content.** A `/Script/...` class named in config needs no cooking (`TryLoadClass` finds native classes), and the default font is an engine startup package.
- **It ignores `ULyraLoadingScreenSubsystem`,** because Lyra's playlists point it at the logo.
- **Reading the setting.** `UCommonLoadingScreenSettings` is declared in the plugin's `Private` folder and is not exported to Python. Read it by reflection: `FindObject<UClass>(nullptr, TEXT("/Script/CommonLoadingScreen.CommonLoadingScreenSettings"))`, then `FStructProperty` `LoadingScreenWidget` on its CDO. `UMordecaiLoadingScreenWidget::GetConfiguredLoadingScreenWidgetClass` does this and is BlueprintCallable, so Tier 2 can call it.

**Seeing it in a playtest:**
- `UMordecaiPlaytestCaptureSubsystem` binds `ULoadingScreenManager::OnLoadingScreenVisibilityChangedDelegate` (through `Collection.InitializeDependency`). On the first show it requests `engine_loading.png`.
  - The delegate fires before the manager adds its widget. That is fine: the request is served at the next viewport draw, by a `bShowUI` Slate capture of the whole window, with the loading screen on top.
- `playtest_boot.py`'s `loading_screen` check FAILs any shown loading screen without a matching `MordecaiLoadingScreen: shown` line, which the widget logs in `NativeConstruct`. Lyra's host logs nothing.
- Never widen the window with `CommonLoadingScreen.AlwaysShow` or a longer hold: both change the player's path.

**Evidence:**
- Before: `Saved/Playtests/20261018-223717-boot/engine_01.png` (the LYRA logo).
- After, on `1d33354`: `Saved/Playtests/20261030-154954-boot/engine_loading.png` (DevTestMap) and `20261030-155056-boot/engine_loading.png` (`--frontend`). Both show "PROJECT MORDECAI" and `loading_screen` PASS.

---

## Testing Gaps

### Headless tests (NullRHI) cannot catch visual/integration bugs

**Problem:** All 370 headless tests passed, but the combat HUD was completely invisible during playtesting. Tests exercised static helper methods (CalcHealthPercent, CalcStaminaTier, etc.) which don't require a widget tree or viewport.

**Root cause:** NullRHI doesn't render anything. Widget trees created from empty Blueprints have null BindWidgetOptional bindings, but since tests never construct the widget or add it to a viewport, the null bindings are never exercised. The tests proved the math was correct but not that anything was visible.

**Fix:** PIE smoke tests (`Scripts/verify_pie_*.py`) run during Play In Editor via Python remote execution. They query live game state: widget visibility, child widget existence, spawn chain integrity, camera mode, component presence. Run via `py Scripts/run_pie_verify.py` after headless tests pass.

**Rule:** PIE smoke tests must pass for **every story, regardless of Execution Mode**. This is now in `agent_rules_v2.md` and `CLAUDE.md` Step 4b.

**PIE has the same blind spot one tier up.** PIE runs against in-editor memory with editor-only settings, so it cannot catch packaging/cook problems (maps or assets not scanned or not cooked), PIE-only code paths (`IsPlayInEditor()`, `LyraDeveloperSettings::ExperienceOverride`), or content that was never saved/committed. Passing PIE is NOT proof a player can use the feature. Any story with player-facing behavior also needs the **Tier 3 packaged playtest** (`py Scripts/package_playtest.py`, then `py Scripts/playtest_boot.py`), and every AC that needs input needs the **Tier 4 real-input playtest** (`py Scripts/playtests/usXXX_<name>.py`) on the same package — see "Packaged Builds & Playability". A lower tier never substitutes for a higher one.

### Smoke tests that call gameplay functions directly pass on unplayable features

**Problem:** `Scripts/verify_pie_inventory.py` passed while no player could pick anything up or open the inventory.

**Root cause:** The script teleported the pawn next to each pickup and called `interaction.try_pickup_focused()` and `subsystem.toggle_pause_menu_to_tab('inventory')` directly. It never pressed F or I, so the input mappings and the real key path were never exercised — and it ran against unsaved in-editor content. It proved the functions work, not that the feature is reachable.

**Fix:**
- Label any check that teleports the pawn, sets state, or calls gameplay/UI functions directly as **logic/diagnostic** — in the script output and in the story's completion notes. It is useful for diagnosis; it is NEVER acceptance evidence for a player-facing AC.
- DO NOT describe a feature as "playable" or "working in game" from Tier 1/Tier 2 results.
- Acceptance of a player-facing AC requires the player path: the Tier 3 packaged playtest for what is on screen, and for anything that needs input, a passing Tier 4 real-input playtest (`py Scripts/playtests/usXXX_<name>.py`, real key/mouse events through the in-game agent bridge) on the same fresh package. The Tier 4 version of this very script, `Scripts/playtests/us079_inventory.py`, presses F and I for real — see "Real-Input Playtests (Agent Bridge, Tier 4)".

### Ticking FTimerManager by hand in a test: one tick per frame, and the first only activates timers

**Problem:** A test activated a melee ability (its windup is a 0.1 s `SetTimer`) and called `World->GetTimerManager().Tick(0.15f)`; the windup never fired. A second `Tick` in the same test did nothing either.

**Root cause:** A timer set before the manager's first tick of the current frame goes into `PendingTimerSet`, which is moved to the active heap only at the END of `FTimerManager::Tick`. And `Tick` returns at once when `HasBeenTickedThisFrame()` (`LastTickedFrame == GFrameCounter`), so a test that never advances frames gets exactly one effective tick.

**Fix:** Advance the frame between ticks: `for (int32 Frame = 0; Frame < 2; ++Frame) { ++GFrameCounter; World->GetTimerManager().Tick(Dt); }` (see `Tests/Recovery/MordecaiRecoveryEnemyTests.cpp`). A test world from `UWorld::CreateWorld` has no game instance, so `GetTimerManager()` is the world's own manager.

**Duration GameplayEffects also need world time (US-101).** A HasDuration GE's expiry timer runs on the world timer manager, but when it fires `FActiveGameplayEffectsContainer::CheckDuration` compares `World->GetTimeSeconds()` with the effect's start time plus its duration (engine `GameplayEffect.cpp:5252-5289`). If the world time has not moved, it re-arms the timer for the remaining time instead of removing the effect. A test world's `TimeSeconds` never advances by itself, so a test that only ticks the timer manager never sees a GE expire. Advance both: `World->TimeSeconds += Dt` next to every `Tick(Dt)` (`FDefenseTestEnv::TickFrames` in `Tests/Recovery/MordecaiRecoveryDefenseTests.cpp`). Start world time above 0 (e.g. 10 s): `UMordecaiGA_Block` treats an activation time of 0 as "no perfect block possible".

### A pawn possessed in a floorless test world is Falling (US-101)

**Problem:** `Mordecai.State.Airborne` follows the movement mode since US-101. In a test world every possessed enemy is Airborne, so a jump-avoidable sweep (every factory sweep, `DA_EnemyAttack_BasicSlash`) passes under it unless the test grounds it first. Found while writing US-101's tests.

**Root cause:** `AController::Possess` → `APawn::Restart` → `ACharacter::Restart` → `CharacterMovement->SetDefaultMovementMode()`. That sets Walking, then switches straight to `MOVE_Falling` when there is no movement base ("Avoid 1-frame delay if trying to walk but walking fails at this location", `CharacterMovementComponent.cpp:1300-1311`). A `UWorld::CreateWorld` test world has no floor, so every AI-possessed enemy (`FRecoveryTestEnv::SpawnEnemy`, `SpawnEnemyOfClass`) is Falling from spawn. An unpossessed pawn (the test player) keeps its initial mode, because `ACharacter::PostInitializeComponents` only calls `SetDefaultMovementMode` when there is no controller and `bRunPhysicsWithNoController` is set.

**Fix:** a test that depends on the movement mode sets it explicitly: `GetCharacterMovement()->SetMovementMode(MOVE_Walking)`. Nothing ticks, so the character stays in that mode. `SetMovementMode` calls `OnMovementModeChanged` synchronously as long as the CMC has an updated component.

### Mordecai has no Lyra teams: every pawn is FGenericTeamId::NoTeam

**Problem (issue #12, N7):** Enemies swarmed the player in Attack state and never did damage. Their attack profiles were fine (no "has no attack profiles" error in PIE).

**Root cause:** The Mordecai experiences add no `ULyraTeamCreationComponent`, so the player and every enemy have `FGenericTeamId::NoTeam` (255). `UMordecaiHitDetectionSubsystem::AreActorsFriendly` compared the ids, found them equal, and filtered the player out of every enemy swing (and every enemy out of the player's).

**Fix:** Sides come from the `Mordecai.Team.Enemy` tag whenever an enemy is involved (both tagged = friends, one tagged = foes). Only when neither is an enemy does the Lyra team id decide, and there NoTeam == NoTeam is right: two co-op players are friends, and friendly fire stays off (AC-003.9). Any new hostility check must do the same — never compare `GetGenericTeamId()` alone for player vs enemy. (A first fix that also made "NoTeam never friendly" turned co-op friendly fire on; `Mordecai.Recovery.Enemy.PlayerSweepsSpareOtherPlayers` guards it.)

### The player's ASC does not exist at BeginPlay or PossessedBy: bind in OnAbilitySystemInitialized

**Problem (N31, found by the issue #12 playtest):** once enemies hit the player, Health sat at 0 for a minute and the player never died. `AMordecaiCharacter` bound its Health→death delegate in `BeginPlay` and `PossessedBy`.

**Root cause:** the player's ASC lives on the PlayerState; the pawn reaches it through `ULyraPawnExtensionComponent`, which `ULyraHeroComponent` initializes on DataAvailable→DataInitialized. For a locally controlled pawn that step waits for `Pawn->InputComponent`, created by `APawn::PawnClientRestart` → `SetupPlayerInputComponent`, after `PossessedBy` (PlayerController.cpp: `PossessedBy` before `ClientRestart`). So `GetAbilitySystemComponent()` is null at both points and the `if (ASC)` bind silently did nothing. game.log order proves it: "Weapon loadout initialized" (PossessedBy) → "Removed 1 Lyra crouch binding" (InitializePlayerInput, right after InitializeAbilitySystem) → "SetupPlayerInputComponent called".

**Fix:** override `ALyraCharacter::OnAbilitySystemInitialized` / `OnAbilitySystemUninitialized` (protected virtuals the base constructor already binds) and bind/unbind there, idempotently. Do not register a second delegate from the same object with `OnAbilitySystemInitialized_RegisterAndCall`: it de-dupes by object, so the second one is silently dropped. Anything else on the player pawn that needs the ASC must do the same or resolve it lazily (the HUD binds through the PlayerState in `AMordecaiPlayerController::CreateCombatHUD`). The US-053 tests missed it because they call `HandlePlayerDeath()` directly on a character without an ASC; `Mordecai.Recovery.Player.*` drives Health to 0 through a pawn-extension-attached PlayerState ASC.

### An enemy that attacks from beyond its weapon's reach swings at air forever

**Problem (issue #12, second cause):** with hostility fixed, a player standing at the spawn still sat at 100/100 for 60 s: all three Frontliners were in Attack and Rooted at ~195 cm.

**Root cause:** the AI enters Attack at `AttackRange` (200, AC-054.2) and roots; the slash's hit shape reaches 150 cm (arc radius, measured centre to centre by `IsPointInArcSector`). Whether an enemy hits depended on where it happened to stop.

**Fix:** `AMordecaiEnemyAIController::GetEffectiveAttackRange()` = `UMordecaiGA_MeleeAttack::GetAttackReach()` (arc radius; circle offset + radius; capsule/box length) of the active profile; `AttackRange` is only the fallback when the melee ability has no profile (issue #47, was `min(AttackRange, reach)`). Any new attacker AI must derive its engage distance from the attack's actual hit shape, never from a separate range number alone.

### UnrealEditor-Cmd exits 0 even when automation tests fail

**Problem:** `Scripts\RunTests.bat` printed "ALL TESTS PASSED" while a test was failing. Its pass/fail decision was the editor's exit code.

**Root cause:** With `-TestExit="Automation Test Queue Empty"`, `UnrealEditor-Cmd` quits through a normal exit request when the queue empties and returns 0 whatever the results were. Failures appear only in the log, as `Test Completed. Result={Fail}` followed by `LogAutomationController: Error:` lines. (Found 2026-10-18; a deliberately failing test gave exit code 0.)

**Fix:** Run tests with `py Scripts/run_tests.py [filter]` (`RunTests.bat` now delegates to it). It parses the log: exit 1 if any test failed, exit 2 if no tests matched or the queue never finished, exit 0 only if at least one test ran and all succeeded. Never judge a raw `UnrealEditor-Cmd ... Automation RunTests` run by its exit code.

### `TestEqual` on strings is case-INSENSITIVE — a case test written with it can never fail

**Problem:** New tests asserting that the bridge emits lowercase ids (`TestEqual(TEXT("active_tab is lowercase"), Actual, FString(TEXT("inventory")))`) PASSED in the red phase while the code still emitted `"Inventory"`.

**Root cause:** `FAutomationTestBase::TestEqual(const TCHAR*, const FString&, const FString&)` and the `TCHAR*`/`FStringView` overloads compare **ignoring case**; `TestEqualInsensitive` simply forwards to them (`Engine/Source/Runtime/Core/Public/Misc/AutomationTest.h:2016-2054`, `Private/Misc/AutomationTest.cpp:2300-2308`).

**Fix:** Use `TestEqualSensitive(What, Actual, Expected)` whenever case matters (ids, GUID strings, anything a tool compares exactly). Its `What` is `const TCHAR*`, so pass `*FString::Printf(...)` for formatted names. And always watch a new test fail before you trust it.

### Headless test worlds: spawned actors skip PostInitializeComponents, native widgets skip NativeOnInitialized

**Problem:** An enemy spawned in a `UWorld::CreateWorld(EWorldType::Game, false)` test world had an ASC with no attribute sets registered (`GetSet<UMordecaiAttributeSet>()` null), and a `NewObject`'d `UMordecaiInventoryWidget` had no widget tree, so the tests only ever exercised fallback branches.

**Root cause:** `AActor::PostActorConstruction` runs `PreInitializeComponents` / `InitializeComponents` / `PostInitializeComponents` only when `World->AreActorsInitialized()`, which `InitializeActorsForPlay` sets (`World.cpp:5912`); without it the ASC never runs `InitializeComponent` (where it registers the owner's attribute-set subobjects) and controllers are never added to the world's controller list. `UUserWidget::Initialize` calls `NativeOnInitialized` only when the widget has a valid player context (`UserWidget.cpp:173`), and `FLocalPlayerContext::IsValid` needs a `ULocalPlayer` whose controller is in the world with `PC->Player` set (`LocalPlayer.cpp:97-110`).

**Fix (see `FBridgeGameTestEnv` in `Source/LyraGame/Tests/Playtest/MordecaiAgentBridgeStateTests.cpp`):**
- After creating the world and its world context, call `World->InitializeActorsForPlay(FURL())` (no game mode needed). Lyra player states additionally need a game state: spawn `ALyraGameState` first (`ALyraPlayerState::PostInitializeComponents` checks it).
- Spawn an `APlayerController`, `NewObject<ULocalPlayer>(GEngine, ULocalPlayer::StaticClass())`, set `PC->Player = LocalPlayer; LocalPlayer->PlayerController = PC;`. Create widgets with `NewObject<T>(World)`, `SetPlayerContext(FLocalPlayerContext(LocalPlayer, World))`, `Initialize()`. Clear `PC->Player` and `LocalPlayer->PlayerController` before destroying the world.
- Spawn AI pawns deferred with `AutoPossessAI = EAutoPossessAI::Disabled` to avoid spawning AI controllers.
- Still not possible headlessly: anything that needs painted geometry or a native `SWindow` (on-screen visibility, widget centres) — test the math with a hand-built `FGeometry::MakeRoot(Size, FSlateLayoutTransform(Scale, Pos))` instead.

### Python names differ from C++/Blueprint names — and smoke tests hid it

**Problem:** `verify_pie_inventory.py` had never run past widget creation: `unreal.WidgetBlueprintLibrary` and `unreal.SubsystemBlueprintLibrary` raised AttributeError. `verify_pie_pause_menu.py` recorded PASS when it couldn't reach its subsystem ("acceptable" fallbacks), and read the property `b_can_pause_game`, which doesn't exist.

**Root cause:** Editor Python uses each class's `ScriptName` and strips prefixes:
- `UWidgetBlueprintLibrary` is `unreal.WidgetLibrary` (`meta=(ScriptName="WidgetLibrary")`). Its `Create` is `BlueprintInternalUseOnly`, so Python can't create widgets with it at all.
- `UAbilitySystemBlueprintLibrary` is `unreal.AbilitySystemLibrary`. Read granted abilities with `asc.get_all_abilities()` + `unreal.AbilitySystemLibrary.get_gameplay_ability_from_spec_handle(asc, handle)` (returns `(ability, is_instance)`); `asc` from `player_state.get_lyra_ability_system_component()`. `GetOwnedGameplayTags` is not a UFUNCTION.
- `USubsystemBlueprintLibrary`'s getters are internal-only, and `GameInstance.get_subsystem` isn't exposed.
- A bool UPROPERTY `bCanPauseGame` is `can_pause_game` in Python.
- `get_all_widgets_of_class(world, cls, True)` returns only top-level widgets, so it misses anything nested in the HUD layout.

**Fix:**
- Find a game-instance subsystem in PIE with `next((s for s in unreal.ObjectIterator(unreal.MyGameInstanceSubsystem) if s.get_outer() == unreal.GameplayStatics.get_game_instance(world)), None)`.
- Pass `top_level_only=False` to find nested HUD widgets.
- Check a name in the live editor (`[n for n in dir(unreal) if 'Widget' in n]`) or grep the header for `ScriptName` before using it.
- Never write a check that records PASS when it can't reach what it is checking. That is a false pass, and it hid both bugs above for months.

### check_editor.py must bind receive socket to multicast port 6766

**Problem:** `check_editor.py` always timed out waiting for the editor, even though `ue_remote_exec.py` worked fine on the same machine.

**Root cause:** `check_editor.py` bound its receive socket to a random port (`sock.bind(("0.0.0.0", 0))`), but UE sends pong responses to the multicast group on port 6766. Since the socket wasn't listening on port 6766, it never received the pong. Meanwhile, `ue_remote_exec.py` correctly used `recv_sock.bind(("", MCAST_PORT))`.

**Fix:** Use separate send/receive sockets. Bind receive socket to `MCAST_PORT` (6766). Add multi-interface fallback for Windows with multiple NICs (Hyper-V, WSL). Match the socket setup in `ue_remote_exec.py`.

### run_pie_verify.py multiline scripts fail in ExecuteStatement mode

**Problem:** `wait_for_pie_world()` always timed out even though PIE was running and `ue_remote_exec.py` worked for single-line commands.

**Root cause:** The check script was a multiline Python string passed as a command-line argument to `ue_remote_exec.py`. Without `--file`, the script uses `exec_mode = "ExecuteStatement"` which only accepts single statements. Multiline scripts cause `SyntaxError: multiple statements found while compiling a single statement`.

**Fix:** Wrap multiline scripts in `exec("...")` to make them a single statement, or use `--file` mode. For inline commands in orchestrator scripts, prefer single-line commands or `exec()` wrapping.

### PIE smoke test scripts must scope all UObject references in a function

**Problem:** After PIE stops, editor logs `FPyReferenceCollector` errors: "World from PIE level still referenced. This reference is preventing the old World from being GC'd."

**Root cause:** Smoke test scripts (verify_pie_hud.py, verify_pie_spawn.py) stored PIE world, controller, pawn, and component references in module-level Python variables. The Python interpreter holds these references after PIE ends, preventing UE's garbage collector from cleaning up PIE objects.

**Fix:** Wrap all test logic in a `def _run():` function so all UObject references are local variables that go out of scope when the function returns. Call `_run()` then `del _run` to clean up the function itself:
```python
def _run():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    # ... all checks using world, pc, pawn ...

_run()
del _run
```

**A leftover global can also crash the next map load.** Every smoke script runs in the editor's `__main__` namespace, so module-level names outlive it. `verify_pie_weapon.py` keeps `pie_world`, `pawn` and others as globals. After PIE ends they still hold the PIE world, and the next map load (`EditorDestroyWorld` → `CheckForWorldGCLeaks`) dies with the fatal "World Memory Leaks". US-100 hit it when `run_pie_verify.py --map` opened MovementTestMap right after the default DevTestMap suite (`Saved/Logs/ProjectMordecai-backup-2026.10.29-13.29.17.log`, 13.29.15-17: `UEditorEngine::CheckForWorldGCLeaks` from `LoadMap`). Since then `run_pie_verify.py` drops every editor-Python global that references a world's objects (`DROP_WORLD_REFS_CODE`) before it stops PIE and before it opens a map, and logs the names it dropped. Still write new scripts with `_run()`.

### Do not load a duplicated map in the same editor-Python command

**Problem:** An asset script called `EditorAssetLibrary.duplicate_asset` for a `.umap` and then immediately called `LevelEditorSubsystem.load_level` for the duplicate. The editor fatally stopped in `UEditorEngine::CheckForWorldGCLeaks` with "World Memory Leaks", even though the script kept no module-level `UObject` references.

**Root cause:** The duplicate operation retains the new standalone `UWorld`/package for the rest of that Python command. Loading the same package asks the editor to replace a world that still has `KEEPFLAGS` references, so the map-load GC check rejects it. `collect_garbage()` cannot safely make this same-command transition.

**Fix:** Make map duplication a two-editor-pass operation. In pass 1, duplicate and explicitly `save_asset` the map, then return without loading it. Restart the editor. In pass 2, detect that the map exists, load it, make the level edits, and save it. `Scripts/us124_create_player_posture_fixture.py` follows this pattern.

### A navigation path query from Python during PIE trips an ensure: check paths in the editor world

**Problem:** `unreal.NavigationSystemV1.find_path_to_location_synchronously(world, start, end)` called from a smoke script during PIE logs a handled ensure (`NavigationSystem.h:297`) instead of quietly returning a path.

**Root cause:** It is a static call on `UNavigationSystemV1` (a `Within=World` class); during PIE the editor resolves its world through the class default object, not the PIE world you passed.

**Fix:** Check navigation paths in the editor world, from the editor script that builds the map (`Scripts/us100_02_create_test_maps.py`). In PIE, check only that navigation data exists (a `RecastNavMesh` actor), as `Scripts/verify_pie_test_maps.py` does.

### One remote exec is one editor frame: a PIE check that needs a later frame must be phased (`PIE_NEXT_PHASE`)

**Problem:** Some behaviour only happens on a later frame: CommonUI releasing a closed menu's Slate tree (issue #28), timers, latent actions. A smoke script that closes and reopens a menu in one exec always gets the still-alive Slate tree back, so it passes even with the bug.

**Root cause:** `ue_remote_exec.py` runs the whole script on the game thread inside one editor tick. Nothing else ticks until it returns.

**Fix:**
- A script that needs another frame prints `PIE_NEXT_PHASE: <reason>` and returns. `run_pie_verify.py` then runs it again after `PHASE_DELAY_S` (2 s), up to `MAX_PHASES` times.
- Derive the phase from PIE state (actors left, widgets that exist, menu open), and keep no Python globals between runs. `verify_pie_inventory.py` uses `WidgetLibrary.get_all_widgets_of_class(world, unreal.MordecaiPauseMenuWidget, False)`, which also finds the pooled, closed menu.
- Print `ALL CHECKS PASSED` only in the last phase, so a single manual run does not look complete.
- Prove the check can fail: run it once on the unfixed binary.

**Do not use painted geometry as evidence in PIE:** with the desktop locked or the editor hidden, the editor ticks PIE (game time advances) but paints no Slate. Every PIE widget, including the always-visible HUD, then reports `get_cached_geometry()` 0x0, so "was painted" checks FAIL and "Slate released" (size 0) checks pass vacuously. The Python name of `USlateBlueprintLibrary` is `unreal.SlateLibrary` (`ScriptName`), not `SlateBlueprintLibrary`.

---

## Packaged Builds & Playability

**Rule: playable in the packaged build, or it isn't done.** Verification ladder — a lower tier NEVER substitutes for a higher one:
1. **Tier 1** — headless automation tests (logic)
2. **Tier 2** — PIE smoke tests, `py Scripts/run_pie_verify.py` (editor integration)
3. **Tier 3** — packaged playtest: `py Scripts/package_playtest.py`, then `py Scripts/playtest_boot.py`. Open every screenshot with the Read tool and state what is visibly on screen.
4. **Tier 4** — real-input playtest on the same fresh package: `py Scripts/playtests/usXXX_<name>.py` (first: `us079_inventory.py`), through the in-game agent bridge (`UMordecaiAgentBridgeSubsystem`, non-Shipping, `-AgentBridge`; `Specs/agent_bridge_v1.md`). Ad hoc: `py Scripts/agent_bridge.py ...` or the `mordecai-play` MCP server (`.mcp.json`). An AC that needs input is accepted only here. Open every `bridge_NN.png`.

Content counts only when saved AND committed: `py Scripts/check_content_committed.py` must pass too. Cite the run dirs (`Saved/Playtests/<run>/report.md` + screenshot paths, for Tier 3 and Tier 4) in the story's completion notes and the body of the closing commit made after the playtests (that commit touches only `stories/`). Report failures as failures — never paper over them. All of this is local Python scripts only (no BuildGraph/Horde/CI/Gauntlet).

### Content loaded by a path string from C++ is not cooked: works in PIE, missing for players

**Problem:** The first packaged playtest (2026-10-18) booted the Mordecai arena with **0 weapons, 0 spells, no combat HUD, and no pause, spell or weapon-cycle keys**, while every headless and PIE test passed. `game.log` had 16 `LogStreaming: Warning: LoadPackage: SkipPackage: /MordecaiCore/...` and `Failed to find object` lines, for `WBP_CombatHUD`, `DA_Weapon_*`, `DA_Spell_*` and `IA_Mordecai_Spell1-4/Pause/WeaponCyclePrev`. They are Warnings, so nothing flagged them.

**Root cause:** Mordecai C++ loads these with literal paths: `LoadClass<...>(nullptr, TEXT("/MordecaiCore/UI/WBP_CombatHUD.WBP_CombatHUD_C"))`, `LoadObject` for starting weapons, spells and input actions (23 `TEXT("/MordecaiCore/...")` sites). The cooker only cooks maps, AlwaysCook primary assets, and whatever those *reference*. A path string inside a function body is not a reference, so those assets never reached the paks. PIE loads everything straight from disk, so it can't see the problem.

**Fix:**
- `Config/DefaultGame.ini` `[/Script/UnrealEd.ProjectPackagingSettings]`: `+DirectoriesToAlwaysCook=(Path="/MordecaiCore")`. All game-feature content is cooked.
- `playtest_boot.py`'s `content_cooked` check now FAILs (exit 1) on any `SkipPackage` / `Failed to find object` for a `/MordecaiCore` path.
- **Rule for new code:** content referenced only from C++ must either live under a cooked directory (all of `/MordecaiCore` is now), or be referenced through a `UPROPERTY` soft/hard pointer on an asset the cooker already includes (a data asset, a Blueprint CDO, experience/pawn data). Never assume "it loads in PIE" means "it ships".

### Tin Tally typography token names are not all runtime style asset names

**Problem:** A native widget called `MordecaiUITypography::Apply(Text, TEXT("meta"))`.
PIE and Tier 1 still drew readable fallback text, but the packaged boot failed
`content_cooked` after requesting the nonexistent package
`/MordecaiCore/UI/TinTally/Fonts/Styles/TS_Tally_meta`.

**Root cause:** `MordecaiUITypography::Apply` builds a class path directly from its string and
returns false when `LoadClass` fails; it does not validate a design-token name or log the failure.
The design vocabulary includes prose names that are not authored `TS_Tally_*` assets. The shipped
runtime styles are the actual files under `Fonts/Styles` (for example `num_m`, not `meta`).
Overriding size and typeface after a failed call made the fallback look plausible and let the
headless presentation test pass without the intended composite font.

**Fix:** Pass an authored runtime style name that matches the component contract (`num_m` for the
combo counter), then override only the documented properties. Presentation tests must assert the
loaded `FontObject` as well as size/typeface, so a failed style load cannot be a false green.
`playtest_boot.py` remains the cook gate: any `/MordecaiCore` package request missing from the build
is a failure even when the fallback is visibly readable.

### Writing a loaded asset into a native CDO crashes packaged builds (GC "Disregard for GC" fatal)

**Problem:** After all of `/MordecaiCore` was cooked, the packaged game crashed about 6s after load: `Fatal error: [GarbageCollectionVerification.cpp] Encountered 4 object(s) breaking Disregard for GC assumptions`, preceded by `LogGarbage: Warning: Disregard for GC object MordecaiGA_Blink /Script/LyraGame.Default__MordecaiGA_Blink referencing MordecaiSpellDataAsset /MordecaiCore/Spells/DA_Spell_Blink... which is not part of root set` (x4 spells). PIE never crashed. Before cooking was fixed, the assets were missing, so the pointers were null and the spells were silently absent instead.

**Root cause:** `AMordecaiPlayerController::GrantCombatAbilities` wrote the loaded `DA_Spell_*` into each spell ability's **class default object** (`SpellClass->GetDefaultObject<...>()->SpellData = Data`). In cooked builds, native CDOs created at startup live in the disregard-for-GC pool. GC verification requires them to reference only rooted or disregarded objects, and a runtime-loaded data asset is neither, so it is fatal. The editor doesn't use that pool, so PIE can't catch it. (Mutating a CDO is also shared state across every instance and every PIE session.)

**Fix:** Never write runtime objects into a CDO (`GetDefaultObject`, `GetMutableDefault`) in game code. Pass per-grant data through the spec instead: `FGameplayAbilitySpec Spec(AbilityClass, Level, INDEX_NONE, /*SourceObject*/ DataAsset)`. The instanced ability picks it up in `OnGiveAbility` (`UMordecaiGA_SpellBase::TakeSpellDataFromSpec`, which skips the CDO; GAS calls `OnGiveAbility` on the CDO when no instance exists).

**Melee had the same latent bug (issue #40), fixed the same way.** A `TArray` cannot be a SourceObject, so the melee grant's SourceObject is the controller that owns `MeleeAttackProfiles`, and `UMordecaiGA_MeleeAttack::TakeAttackProfilesFromSpec` copies them in `OnGiveAbility` (it skips the CDO and keeps profiles the ability class already has). Don't write the instance after `GiveAbility` instead (the enemy pattern): that reaches only the server's instance. An owning client builds its own instance of a `ReplicateNo` ability when the spec replicates (`FGameplayAbilitySpec::PostReplicatedAdd` -> `ASC::OnGiveAbility`), and only that call sees the spec.

**A native CDO write doesn't even reach new instances.** `NewObject` of a native class, with its own CDO as the template, copies only `Config` properties from the CDO (`FObjectInitializer::InitProperties` fast path in `UObjectGlobals.cpp`; `UClass::GetPropertyLinkFlags` in `Class.cpp`). Every other property comes from the C++ constructor. So the melee CDO write never reached the `UMordecaiGA_MeleeAttack` instance (the red run of the melee grant tests showed it); it only planted the crash. The same holds for actors spawned from a native class (`SpawnActor` uses the CDO as the template). Blueprint classes are no safer: their instances copy the Blueprint-owned properties, but native-owned ones only from a custom list of values that differed from the native parent's CDO when the class loaded (`UBlueprintGeneratedClass::InitPropertiesFromCustomList`). A runtime CDO write does not reliably reach new instances of any class. Pass per-grant data through the spec.

### Desktop screenshots are black when the workstation is locked

**Problem:** The first packaged playtest (2026-10-18) loaded the Mordecai experience correctly, but all three window screenshots were pure black (mean 0.0, stddev 0.0), and every sample point reported another window on top of the game.

**Root cause:** The workstation was locked (`LogonUI.exe` running). While the session is locked, desktop capture (`PIL.ImageGrab`, BitBlt) returns black for the whole screen, and `SetForegroundWindow` fails. Unattended agent runs (nightly cron) usually happen on a locked machine, so desktop capture can never be the agent's eyes.

**Fix:** The game captures itself. `UMordecaiPlaytestCaptureSubsystem` (non-Shipping only, enabled by `-PlaytestCapture`) waits for `ULyraExperienceManagerComponent::IsExperienceLoaded()`, then calls `FScreenshotRequest::RequestScreenshot(<dir>/engine_NN.png, bShowUI=true, false)` on a schedule (`-PlaytestShotDir= -PlaytestShots= -PlaytestShotDelay= -PlaytestShotInterval=`). The viewport reads its own rendered frame, so it doesn't depend on the desktop. `playtest_boot.py` passes these flags automatically and treats `engine_NN.png` as the primary evidence. Quick check for a locked session: `Get-Process LogonUI`.

### A game executable built months ago is not "the game"

**Problem:** Months of stories were marked done, but `Binaries/Win64/LyraGame.exe` dated from 2026-04-09 and `PackagedBuilds/` was empty — the game had never been packaged. Everything after ~US-057 had only ever run in the editor; nobody had seen it the way a player would.

**Root cause:** Nothing in the loop produced a packaged build, and nothing tied a build to the commit being delivered. A stale exe or an editor session keeps "working" while the shipped code/content diverges.

**Fix:**
- Package from the commit you are delivering: `py Scripts/package_playtest.py` (Development Win64, iterative cook, cooks `L_LyraFrontEnd`, `DevTestMap`, `MovementTestMap` and `CombatTestMap`). Flags: `--clean` (full cook, no `-iterate`), `--all-maps` (adds `-CookAll -CookMapsOnly`: every map, plus the four defaults), `--config Development|DebugGame|Shipping` (Shipping strips dev features; DebugGame's binary is `LyraGame-Win64-DebugGame.exe`, run it with `playtest_boot.py --exe`), `--dry-run` (print the UAT command). Commit first so the build is not dirty.
- It writes `PackagedBuilds/Playtest/build_info.json` (`commit`, `branch`, `dirty`, `dirty_files`, `dirty_count`, `dirty_fingerprint`, `source_changed_during_build`, `built_at`, `config`, `maps`, `all_maps`, `game_exe`, `uat_log`) only on success, and logs UAT to `Saved/Playtests/package-<YYYYmmdd-HHMMSS>.log`. On failure, read that log — do not guess.
- Boot it with `py Scripts/playtest_boot.py` (`--map`, `--frontend`, `--expect-experience`, `--timeout`, `--settle`, `--shots`, `--shot-interval`, `--fail-on-errors`, `--keep-running`, `--exe`). Its staleness gate exits 2 with `STALE BUILD` if `build_info.json` is missing/unreadable, the build commit != `git rev-parse HEAD`, the tree changed while UAT ran, packaged binaries/paks are newer than `built_at`, a clean build now has uncommitted changes under `Source/`, `Plugins/`, `Content/`, `Config/` or the `.uproject`, or a dirty build's dirty-file list or uncommitted content no longer matches. Fix it by committing and re-packaging. `--allow-stale` only downgrades the gate to a warning in the report — use it for diagnosis, NEVER as evidence for a story.
- Exit codes: `0` all checks pass; `1` the game failed (wrong experience, crash, timeout) — fix the game; `2` infrastructure (exe missing, stale build, window not found, git error) — fix the build/environment.
- The real binary is `PackagedBuilds/Playtest/Windows/ProjectMordecai/Binaries/Win64/LyraGame.exe`; `PackagedBuilds/Playtest/Windows/LyraGame.exe` is only a bootstrapper. Never use `Binaries/Win64/LyraGame.exe` as playtest evidence.
- Packaging is slow (first package can take an hour+; iterative cooks are faster). That cost is accepted — the "fast" loop shipped nothing playable.

### `-game` on the editor binaries does not load the Mordecai experience — use the packaged build

**Problem:** To smoke-test the agent bridge without packaging, the game was started from the editor binaries in standalone mode: `UnrealEditor.exe ProjectMordecai.uproject /MordecaiCore/Game/Maps/DevTestMap -game -windowed ... -AgentBridge`. The bridge's `ping` reported `"experience": "B_LyraDefaultExperience"`: no pickup was ever focused, no `[F] Pick up` prompt, no inventory, and I did nothing. The same map loads `B_MordecaiArenaExperience` in PIE and in the packaged build.

**Root cause:** `game.log` shows `LogLyraExperience: Error: EXPERIENCE: Wanted to use LyraExperienceDefinition:B_MordecaiArenaExperience but couldn't find it, falling back to the default)` followed by `Identified experience LyraExperienceDefinition:B_LyraDefaultExperience (Source: Default)`. `AMordecaiGameMode::DefaultExperience` does name the experience, but in `-game` mode on the editor binaries `LyraAssetManager` cannot find the GameFeature plugin's experience at that point, so Lyra falls back. (Why the asset manager misses it in this mode was not chased further.)

**Fix:** Never use `UnrealEditor.exe <uproject> <map> -game` as a real-game check, and never as evidence. Package (`py Scripts/package_playtest.py`) and run the packaged build (`playtest_boot.py`, the Tier 4 scripts, `agent_bridge.py launch`). Whatever launches the game, check the experience first (`ping.experience`, or the `Identified experience` log line): `B_LyraDefaultExperience` means you are not testing Mordecai.

**Evidence:** the C++ bridge smoke run of 2026-10-20 (first `ping`: `experience: B_LyraDefaultExperience`; the log lines above).

---

## Real-Input Playtests (Agent Bridge, Tier 4)

Lessons from building and first running the in-game agent bridge (`UMordecaiAgentBridgeSubsystem`, `Scripts/agent_bridge.py`, `Scripts/mordecai_play_mcp.py`, `Scripts/playtests/us079_inventory.py`; contract `Specs/agent_bridge_v1.md`). The first real Tier 4 run, `Saved/Playtests/20261020-144643-us079` (a diagnostic `--allow-stale` build), found two bugs: the FName case lesson below, and "CommonUI Menu input mode blocks every unbound key" under UMG Widget Blueprints. Both were invisible at Tier 1, Tier 2 and against the Python fake bridge.

### Packaged builds do not preserve FName case: `FName("inventory").ToString()` returned "Inventory"

**Problem:** In the first Tier 4 run, tapping I really did open the pause menu on the inventory tab (`bridge_02.png`), but `wait_until('pause_menu.open==true && pause_menu.active_tab=="inventory"')` timed out: the packaged game reported `active_tab='Inventory'` (check `menu_opens_inventory` FAIL, five dependent checks SKIPped). Tier 1, PIE and the 189 offline Python tests against the fake bridge all saw `inventory`.

**Root cause:** `WITH_CASE_PRESERVING_NAME` is defined as `WITH_EDITORONLY_DATA` (`Engine/Source/Runtime/Core/Public/UObject/NameTypes.h:33`), which is 0 in a cooked game. Without it an FName keeps ONE spelling per case-insensitive name: whichever was registered first. The reflected parameter name `Inventory` of `UMordecaiInventoryWidget::BindToInventory(UMordecaiInventoryComponent* Inventory, ...)` (`MordecaiInventoryWidget.h:187`, registered by the generated code at module startup) registered before the tab id `FName(TEXT("inventory"))`, so the tab id's `ToString()` is `"Inventory"`. The `character` tab becomes `"Character"` the same way (`ACharacter`). The bridge first exported `GetActiveTabId().ToString()` as-is (it now lowercases it through `CanonicalNameId`), and `wait_until`'s string `==` is case-sensitive (`ValuesEqual` in `MordecaiAgentBridgePredicate.cpp`). Editor builds (Tier 1, PIE) preserve case, so they show the spelling you typed.

**Fix:**
- Never compare FName-derived strings case-sensitively across PIE and the package — in game code, tests, bridge state or playtest scripts. Compare `FName`s as `FName`s (case-insensitive), or lowercase both sides.
- Code that exports an FName as text (JSON state, save data, anything a tool string-compares) emits a canonical string: `.ToString().ToLower()`, or keep the id as an `FString` in the first place. Never rely on `ToString()` returning the spelling you wrote.
- Tier 4 scripts compare ids lowercase. A headless test can check the canonicalization, but cannot reproduce the bug (editor builds preserve case).

**Evidence:** `Saved/Playtests/20261020-144643-us079/report.md` check 36; the files and lines above.

### Lyra's loading screen eats ALL Slate input outside the editor — wait for `ping.ready`

**Problem:** Input sent to the packaged game as soon as the log shows `OnExperienceLoadComplete` never reaches the game, although the same input works in PIE. The bridge's first `ping` after the experience loaded reported `loading_screen: true`; `ready` came about 2-3 s later.

**Root cause:** CommonLoadingScreen registers `FLoadingScreenInputPreProcessor` while the loading screen is shown. It eats every key, analog, mouse-move, button and wheel event by returning `CanEatInput()`, which is `!GIsEditor` (`Plugins/CommonLoadingScreen/Source/CommonLoadingScreen/Private/LoadingScreenManager.cpp:99-123`) — so it never eats input in PIE. The screen also lingers `HoldLoadingScreenAdditionalSecs = 2.0f` after the experience loads (`CommonLoadingScreenSettings.h:39`). A player sees the loading screen and waits; a script does not.

**Fix:** Send input only once the bridge's `ping.ready` is true (`experience_loaded && !loading_screen && has_pawn`). `Bridge.launch()` waits for it, so `agent_bridge.py launch`, the playtest scripts and the MCP `launch_game` do too. Don't bypass the preprocessor: it is the player's path. (Same root as "Keep `--settle` at 3s or more" for Tier 3 screenshots.)

**Evidence:** the files and lines above; `Specs/agent_bridge_v1.md` §4 `ping`.

### Injecting real input: the ways it crashes or silently does nothing

**Problem:** The obvious ways to inject input into a running game crash it, get dropped without a trace, or click the wrong place on a locked desktop. (Found from the engine source while building the agent bridge.)

**Root cause and fix:**
1. **`FInputKeyEventArgs` with a null `Viewport` crashes.** `FInputKeyEventArgs::CreateSimulated(...)` defaults to `Viewport = nullptr` and `InputDevice = INPUTDEVICEID_NONE` (`Engine/Source/Runtime/Engine/Private/InputKeyEventArgs.cpp:30-37`), and `UGameViewportClient::RemapControllerInput` dereferences `InOutEventArgs.Viewport->IsPlayInEditorViewport()` (`GameViewportClient.cpp:690`). Always pass the real viewport. Better: don't inject at the viewport at all, because that skips the Slate input preprocessors and focus routing a player's input goes through. Inject Slate events (`FSlateApplication::ProcessKeyDownEvent`/`ProcessKeyUpEvent`/`ProcessAnalogInputEvent`/`ProcessMouse*Event`), as the bridge does.
2. **`INPUTDEVICEID_NONE` input is silently dropped.** `Config/DefaultInput.ini:34` sets `bFilterInputByPlatformUser=True`, so `APlayerController::InputKey` returns false for any device that the player's platform user does not own (`PlayerController.cpp:2412-2416`), and `INPUTDEVICEID_NONE` maps to no user. Use `IPlatformInputDeviceMapper::Get().GetDefaultInputDevice()` for gamepad events (`FMordecaiAgentBridgeInput::SendKey` / `SendAnalog` in `MordecaiAgentBridgeInput.cpp`).
3. **Mouse clicks on a locked desktop need Slate's in-memory cursor, and Slate takes it back mid-click.** The OS cursor cannot be moved while the session is locked (`SetCursorPos` fails there), so hover and click hit-testing use the wrong position. Switch Slate's cursor user to a virtual cursor with `FSlateApplication::UsePlatformCursorForCursorUser(false)` and move that. Slate swaps back to the OS cursor **synchronously inside your own mouse-down** when CommonInput switches the input method to MouseAndKeyboard (any earlier gamepad key; `UCommonInputSubsystem::RecalculateCurrentInputType`, `CommonInputSubsystem.cpp:298-303`), and after more than 3 real OS mouse moves (`SlateApplication.cpp:6211`). The next synthesized move then lands at the OS cursor, the pressed `SButton` (the captor) gets `OnMouseLeave`, and `SButton::OnMouseButtonUp` does not click because it is not hovered. So: re-install the virtual cursor after every injected mouse event and every frame while a button is down, and send a **non-synthetic** `ProcessMouseMoveEvent` at the click position right before the up (the captor gets `OnMouseEnter` again, `SlateApplication.cpp:5725-5736`). Report "virtual cursor" from live Slate state (the cursor user's cursor != `GetPlatformCursor()`), never from a flag you set.
4. **An inactive (backgrounded or locked) app ignores device input** unless `FSlateApplication::SetHandleDeviceInputWhenApplicationNotActive(true)`. Restore user-0 focus to the game viewport only when the user-0 focus path holds **no live widget at all** — not merely when `GetUserFocusedWidget(0)` is null (that only pins the leaf; when a focused button is destroyed, a player's keys still bubble along the live part of the path, `SlateUser.cpp:160-163`, `WidgetPath.h:240`) — and never while the CommonUI router is in Menu mode.
5. **Auto-repeat like the devices, not "every held key".** A Windows keyboard repeats only the most recently pressed key (pressing another key moves the repeat; the first never resumes), so after a `FlushPressedKeys` only that key is re-pressed through `Input.AutoReconcilePressedEventsOnFirstRepeat`. XInput repeats every held button on its own schedule (`InitialButtonRepeatDelay` 0.2 s, `ButtonRepeatDelay` 0.1 s from Input.ini, `XInputInterface.cpp:51-55, 339-354`). And send each analog axis **once per frame**: `UPlayerInput` sums the samples it gets in a frame (`PlayerInput.cpp:324`), so a second sample doubles the value. A real pad also sends digital threshold buttons (`Gamepad_LeftTrigger`, `Gamepad_LeftStick_Up`, ...) when an axis passes 30/255 or the thumb dead zones (`XInputInterface.cpp:260-292`); bindings on those keys never fire from analog events alone.

**Evidence:** the files and lines above; `Specs/agent_bridge_v1.md` §1 and §4 (`key`, `mouse`).

### Reading SLATE_SCOPE members of `FSlateUser` from game code (cursor, focus path)

**Problem:** The bridge needed to know, live, whether Slate's cursor user is on the in-memory cursor, and whether user 0's focus path still holds any live widget. `FSlateUser::GetCursor()`, `GetWeakFocusPath()`, `GetFocusPath()` and `HasValidFocusPath()` exist but do not compile from LyraGame: "cannot access protected member".

**Root cause:** They are declared under `SLATE_SCOPE:` (`Framework/Application/SlateUser.h:129`), which `SlateScope.h` defines as `public` only inside the Slate module and `protected` everywhere else. There is no public equivalent (`GetUserFocusedWidget` pins only the leaf; nothing public tells you which cursor the user has).

**Fix:** Read them through a pointer to the inherited member formed via a derived class (legal per C++ [class.protected]); the derived type is never instantiated and nothing in Slate changes. See `FSlateUserReadAccess` in `Source/LyraGame/Mordecai/Playtest/MordecaiAgentBridgeInput.cpp`:
```cpp
struct FSlateUserReadAccess : public FSlateUser
{
	FSlateUserReadAccess() = delete;
	static TSharedPtr<ICursor> CursorOf(const FSlateUser& User)
	{
		TSharedPtr<ICursor> (FSlateUser::*Getter)() const = &FSlateUserReadAccess::GetCursor;
		return (User.*Getter)();
	}
};
// virtual cursor active: CursorOf(*Slate.GetCursorUser()) != Slate.GetPlatformCursor()
```
Use it read-only. Prefer a public API whenever one exists.

### Twin-stick aim: deadzone once, and a gameplay cursor needs uncaptured physical motion (issue #34)

**Problem:** Right-stick aim felt as if it had a roughly 0.36 deadzone despite a configured 0.2
threshold, while packaged mouse aim passed bridge-cursor tests but a real mouse could not move the
aim point.

**Root cause:** Enhanced Input's radial `UInputModifierDeadZone` rescales the post-threshold value.
Rejecting the resulting value against 0.2 again in the gameplay handler applies the threshold
twice. Separately, `CapturePermanently_IncludingInitialMouseDown` with a hidden cursor keeps the
physical cursor pinned/captured; moving Slate's in-memory cursor does not prove a player's OS mouse
can update cursor-ground projection.

**Fix:** Apply the right-stick deadzone only on the mapping and let the handler accept every
non-zero mapped value. Give the movement stick its own deadzone. For mouse aim, use
`CaptureDuringMouseDown` with `bHideCursorDuringViewportCapture=false`, show a hit-test-invisible
UMG reticle while CommonInput reports MouseAndKeyboard, hide it for Gamepad, and deproject the live
cursor every local-player tick. Reject projected points within the capsule radius to prevent
near-centre jitter. Acceptance must use Win32 `SetCursorPos`/`SendInput`; the bridge's virtual Slate
cursor remains useful for other playtests but cannot prove this physical-mouse contract.

### A Win32 playtest harness must opt into DPI awareness before mapping viewport coordinates (issue #178)

**Problem:** US-001 asked the Python harness to move the physical cursor to viewport pixel
`(1100, 360)` in a 1280×720 packaged game. On a 150% display, the DPI-unaware harness saw
`GetClientRect` as 853×480 and passed the unscaled viewport coordinate to `ClientToScreen`, so
the OS cursor landed outside the game and aim stayed near yaw 135 instead of +Y/yaw 90.

**Root cause:** DPI awareness is per process. The game and the Python harness can see different
coordinate spaces on the same monitor: bridge `game.viewport_size` is real viewport pixels,
while Win32 virtualizes `GetClientRect` for a DPI-unaware caller.

**Fix:** Every playtest and capture entry point calls the idempotent shared
`Scripts/capture_dpi.py` helper before any Win32 window/cursor API. It selects per-monitor-v2
awareness on Windows, falls back through older APIs, and is a no-op off Windows. Normal
playtests log awareness, physical client/viewport size, monitor DPI/scale and monitor name but
may remain 1280×720. Marketing launches (`-MordecaiMarketingCapture`) and packaged gallery
captures run the shared preflight and fail non-zero below 1920×1080 with those actual metrics.
Still scale viewport coordinates by `client_size / viewport_size` as a fallback for mismatched
client sizes, warn when `viewport_size` is unavailable, and—when bridge `focus.cursor` is
available—assert that Slate reports the intended viewport landing point. Do not infer success
only from `SetCursorPos` returning nonzero.

### The `mcp` Python SDK 2.x moved FastMCP: `mcp.server.fastmcp` raises ModuleNotFoundError

**Problem:** `from mcp.server.fastmcp import FastMCP`, the import in every 1.x example, raises `ModuleNotFoundError` after `pip install mcp` (2.3.0).

**Root cause:** In 2.x the FastMCP server became `MCPServer` in `mcp.server.mcpserver`; `mcp/server/fastmcp.py` is a stub that only raises. The constructor's positional argument order changed as well.

**Fix:**
- `from mcp.server.mcpserver import MCPServer, Image` and `from mcp.server.mcpserver.exceptions import ToolError`. Pass every constructor argument except `name` by keyword: `MCPServer(name, version=..., instructions=...)`.
- Declare tools with `@mcp.tool(name=..., structured_output=False, description=...)`.
- Raise `ToolError(message)` for anything the model must see (a refused STALE build, a gameplay timeout, a lost connection).
- stdout is the stdio protocol channel: log to stderr only.
- Pin it: `Scripts/requirements.txt` has `mcp>=2.3,<3`. Install once with `py -m pip install -r Scripts/requirements.txt`; `mordecai_play_mcp.py` exits 2 with that hint when the SDK is missing.

**Evidence:** `Scripts/mordecai_play_mcp.py:64-65` (imports), `:496` (`MCPServer(...)`), `:500` (first `@mcp.tool`); `Scripts/requirements.txt`.

### A bridge hold must count simulated time: wall time lets a frame hitch eat the input (B3, US-100)

**Problem:** us001's `move_*` and us054's `respawn_moves` failed now and then with a few cm of movement after a 0.4 s hold. The `key` response had the evidence: `"held_s":0.464,"frames":3`. The packaged game hitches for a few hundred ms after a `screenshot`, and often in its first launches after a package (us001 runs first in a sweep: 31-46% of its holds ran under 30 fps in every sweep).

**Root cause:** the bridge ticks on the core ticker, at the END of the frame, after the world tick (`LaunchEngineLoop.cpp`: `GEngine->Tick` ... `FTSTicker::GetCoreTicker().Tick`). A long frame's duration is the NEXT frame's delta. A hold released on wall time went up at the end of the long frame, so the frame that simulated those 400 ms had the key up.

**Fix:** `FMordecaiAgentBridgeHoldClock`.
- It sums `FApp::GetDeltaTime()` of each frame after the input went down, never the start frame's.
- Each delta is capped at the world's `MaxUndilatedFrameTime` (0.4 s), because `AWorldSettings::FixupDeltaSeconds` simulates no more.
- It releases at the frame boundary nearest to `hold_s`. The time the current frame has taken so far (`FPlatformTime::Seconds() - FApp::GetCurrentTime()`) is a lower bound on the next delta. So a long hold stays down through a hitch, and a 0.05 s click goes up before it (held through it, the click would read as a heavy attack).
- A wall-time cap of `hold_s` + 10 s keeps a key from staying down for good.
- Responses carry `simulated_s` next to `held_s`.

Rule: any bridge timing that must match what the game simulated counts capped frame deltas, not `FPlatformTime`.

### Test maps per playtest: DevTestMap's swarm kills the player, and a new map needs its own GameMode Override (T1, issue #46)

**Problem:** Every Tier 4 script played DevTestMap.
- Its three Frontliners stand 600-640 cm from the PlayerStart, inside the AI's 900 cm AggroRange. From the first frame they swarm the spawn, shove and body-block the player, and since issue #12 they kill a standing player in about 10 s.
- So movement, sprint, dodge, attack and spell checks that need no enemy failed on a dead or shoved player: 14 checks in the `c7e4b8d` sweep (`Saved/Playtests/20261027-085120-sweep`). Which check died changed from run to run.
- A death guard in the scripts would only hide the cause.

**Root cause:** one map served every concern, and a script plays exactly one map. `PlaytestRun.MAP` is launched once and there is no travel, so moving checks off the swarm means giving them their own maps.

**Fix (US-100):**
- Two test maps under `/MordecaiCore/Game/Maps`, in the default cook:
  - `MovementTestMap`: no enemies. It keeps DevTestMap's frame (PlayerStart (0, 0), lane L1 at y = -800), so us001's and us083's waypoints did not change.
  - `CombatTestMap`: a dummy that never moves or aggroes, and an attacker that holds its spot.
- Every script declares its `MAP`, and the kit's `map` check FAILs a run that loaded another map. The experience check alone cannot tell the maps apart, because they all load `B_MordecaiArenaExperience`.

How to make a map that works in the package (`Scripts/us100_02_create_test_maps.py`):
1. **World Settings GameMode Override = `MordecaiGameMode`.** Python can write it: `ws.set_editor_property('default_game_mode', unreal.MordecaiGameMode)`, because `DefaultGameMode` is EditAnywhere.
   - `GlobalDefaultGameMode` is `B_LyraGameMode` (`Config/DefaultEngine.ini`). Without the override the map gets no `AMordecaiGameMode`. In the package it then loads `B_LyraDefaultExperience`, and there is no respawn, arena reset or kill count (`player.kills` is null).
   - Set no World Settings experience. `AMordecaiGameMode::InitGame` appends `?Experience=B_MordecaiArenaExperience` only when nothing else names one, and `DefaultGameplayExperience` is EditDefaultsOnly anyway.
2. **PIE hides a missing override.** The PIE-only `ExperienceOverride` applies to every map in PIE. Only a Tier 1 test that reads the map's World Settings, or the Tier 3 boot (`py Scripts/playtest_boot.py --map <map>`), catches it.
3. **`LevelEditorSubsystem.new_level(path, False)` is destructive and not idempotent.**
   - It returns False (and logs an error) when the asset already exists.
   - When it succeeds it destroys the open editor world without a save prompt, so unsaved edits there are lost silently.
   - So check `EditorAssetLibrary.does_asset_exist` first. On a re-run, load the map and delete only the script's own actors. Make sure nothing is dirty before creating a map.
   - `is_partitioned_world=False` keeps the map one `.umap` with no `__ExternalActors__`.
4. **Build the navmesh and save it in the map.** No project ini overrides navigation, so the engine default `RuntimeGeneration=Static` applies and the packaged game never builds a navmesh.
   - `RebuildNavigation` is a no-op until the world has navigation data: `FNavigationSystemExec::Exec_Runtime` runs `Build()` only when `NavDataSet.Num() > 0` (`NavigationSystem.cpp`). A NavMeshBoundsVolume spawned in the same Python call only queues a bounds update, which a nav tick or a map load processes; one remote exec is one editor frame, so that never happens before your save. On a map just made with `new_level`, the first run of us100_02 saved a CombatTestMap with a volume and no navmesh (no `UNavigationSystemV1::Build started` in the log).
   - So: add the volume, save the map, reload it (`load_level`; the load spawns `RecastNavMesh-Default` from the saved volume), fetch the editor world again (the old one's Python wrappers are gone), then build blocking: `unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')`. Reload on every run, not only on a new map: a rerun replaces the volume, and the reload drops the old one's registered bounds.
   - Assert `not unreal.NavigationSystemV1.is_navigation_being_built(world)`, a RecastNavMesh actor, and a valid, non-partial `find_path_to_location_synchronously` (in the editor world, not in PIE: see "A navigation path query from Python during PIE trips an ensure"), raise on any failure, then `save_current_level()`.
   - Rebuild after any geometry change.
5. **Never build lighting.** The project is Lumen-only, so use Movable lights, no reflection captures and no `_BuiltData`. `*_BuiltData.uasset` is gitignored: it would reach the cook from the working tree but never the commit.
6. **Reload DevTestMap at the end of a map script.** `run_pie_verify.py` PIEs whatever map the editor has open. The DevTestMap smoke tests (`verify_pie_enemies.py`, `verify_pie_inventory.py`, ...) fail on any other map. A test map's Tier 2 run names it: `py Scripts/run_pie_verify.py --map <map> --tests spawn,hud,test_maps`.
7. **Enemy stats are EditDefaultsOnly, so a test enemy is a Blueprint subclass, never an instance override.**
   - `BP_MordecaiEnemy_TestDummy` and `BP_MordecaiEnemy_TestAttacker` hold `DefaultMoveSpeed` 0 and `DefaultMaxHealth` 200 on their CDOs.
   - AI ranges live on an AI-controller Blueprint subclass: `BP_MordecaiEnemyAI_TestDummy`, AggroRange 0.
   - An override on a placed actor is invisible in the editor and logs a `LogMordecaiEnemy` error (N13).
   - Keep `DefaultAbilities` and `EnemyAttackProfiles` on an inert dummy (make the AI inert instead). Otherwise `ValidateContent` and `TryEnterAttackState` log errors in every run.
8. **Exactly one PlayerStart.** Respawn goes to `FindPlayerStart`, which picks among several PlayerStarts at random, so a "respawned within 150 cm of the spawn" check would become a coin flip.
9. **Place a fixed attacker more than its AggroRange (3D) from the PlayerStart and from every scripted spot except the one where the script means to fight.** After a respawn, `ResetArena` puts every enemy back at its spawn. A spawn inside AggroRange of the PlayerStart re-aggroes at once, which is DevTestMap's `arena_reset` failure.

Test fixture maps need no playlist: they are launched by `--map` (`playtest_boot.py`, the kit's `MAP`, `agent_bridge.py launch --map`), never by a player.

**Evidence:**
- Sweeps `Saved/Playtests/20261027-085120-sweep` (`c7e4b8d`, the 14 checks lost to the swarm) and `20261028-090808-sweep` (`f21525f`).
- The research behind steps 1-9: `Config/DefaultEngine.ini` (`GlobalDefaultGameMode`), `MordecaiGameMode.cpp` (`InitGame`), `LevelEditorSubsystem.cpp` (`new_level`), `NavigationSystem.cpp` (`FNavigationSystemExec::Exec_Runtime`: `RebuildNavigation` → `Build` only with `NavDataSet.Num() > 0`; `PerformNavigationBoundsUpdate`).
- Step 4's first-run failure: `Saved/Logs/ProjectMordecai-backup-2026.10.29-13.29.17.log` (13.24.55, `Cmd: RebuildNavigation` with no Build after it; the 13.25.04 rerun on the existing map built).
- The recipe works in the package: on `9904cde` both maps boot `B_MordecaiArenaExperience` (`Saved/Playtests/20261029-175527-boot`, `-175546-boot`) and the CombatTestMap attacker hits and resets (`20261029-175647-us054combat`); `stories/done/US-100-recovery-playtest-test-maps.md`.

---

## Static Mesh Import

### UE 5.7 unattended FBX import needs the legacy factory for named UCX

**Problem:** An unattended Python import either crashed in Content Browser
sync, silently discarded every authored `UCX_*` hull, or produced apparently
mirrored bounds when compared directly with a right-handed source catalog.

**Root cause:** `AssetImportTask` defaults to Interchange in UE 5.7.
Interchange did not preserve these named UCX hulls, and its commandlet path
attempted `SyncBrowserToAssets`. An explicit `FbxFactory` preserves the hulls.
The legacy FBX importer also performs the correct handedness conversion from
right-handed FBX source coordinates to Unreal coordinates: it negates source Y.
Do not mirror the result after import. Thus
source bounds `(MinY, MaxY)` become UE bounds `(-MaxY, -MinY)`.

**Fix:** For a deterministic `-run=pythonscript` static-mesh import:
- pass an explicit `unreal.FbxFactory` and configured
  `FbxImportUI.static_mesh_import_data`;
- disable the Interchange FBX feature flag so the explicit legacy factory and
  its Nanite/material/lightmap-UV options are honored;
- disable `Interchange.FeatureFlags.Import.SyncToBrowser` for the commandlet;
- convert catalog bounds and any direction-dependent contracts to UE space
  before comparing them with the imported asset;
- read back bounds (within an explicit tolerance), source identity, hulls,
  slots, Nanite, build scale, lightmap-UV settings, and saved packages;
- never add a post-import Geometry Script reflection or negative build/actor
  scale to "correct" handedness. That mirrors visually correct imported art
  and can desynchronize render geometry from named UCX collision.

---

## Build System

### UBA memory loop kills compilation indefinitely on high-memory machines

**Problem:** `Build.bat` hangs forever. UBT log shows thousands of `UbaSessionServer - Killed process Module.LyraGame.1.cpp (Compile [x64]) (<1ms) - Low on memory` lines. The DLL never gets linked.

**Root cause:** Unreal Build Accelerator (UBA) manages parallel compilation and has a kill threshold at ~95% of system RAM. On machines with 60+ GB RAM and heavy background usage (Claude Code, browsers, etc.), the threshold is exceeded before even a single `cl.exe` instance finishes compiling a unity file (~500-600 MB). UBA kills the process and immediately retries, creating an infinite retry loop. No compilation units ever complete.

**Fix:** Bypass UBA with the `-NoUBA` flag and limit parallelism to avoid swapping:
```powershell
& "Engine\Build\BatchFiles\Build.bat" LyraEditor Win64 Development `
  -Project="path\to\ProjectMordecai.uproject" `
  -WaitMutex -FromMsBuild -NoUBA -MaxParallelActions=4
```
This uses UBT's built-in Parallel executor instead of UBA. `-MaxParallelActions=4` keeps memory usage under control. A full 22-action rebuild completes in ~75 seconds vs. hanging forever with UBA.

**The same loop hits `package_playtest.py` at the `LyraGame.exe` link (2026-10-23, issue #40).** UAT builds through UBA and takes no `-NoUBA`. The game target's unity compiles all succeeded, then `UbaSessionServer - Killed process LyraGame.exe (Link [x64]) ... Low on memory (34.5gb/36.2gb)` repeated about 141,000 times until the 2 h tool timeout killed the run (`Saved/Playtests/package-20261023-091641.log`). The monolithic link pushes commit charge about 15 GB above an idle ~20 GB, past UBA's threshold, on a 32 GB machine with a small system-managed page file. Without UBA the same link took 24 s, because the page file can grow. Fix: build the game target first with the same target arguments UAT uses, then package; UAT then finds it up to date:
```powershell
& "Engine\Build\BatchFiles\Build.bat" LyraGame Win64 Development `
  -Project="path\to\ProjectMordecai.uproject" -remoteini="path\to\ProjectMordecai" `
  -WaitMutex -FromMsBuild -NoUBA -MaxParallelActions=4
py Scripts/package_playtest.py
```
The loop never fails the build, so watch the UAT log for `Low on memory` and stop early instead of waiting out the timeout.

**Pre-build the game target AFTER committing, not before (US-101, 2026-10-30).** UBT's adaptive non-unity build takes its working set from `git status` ("Using 'git status' to determine working set for adaptive non-unity build"): changed files compile on their own, outside the unity blobs.
- A `LyraGame` build made while the change was uncommitted is therefore not the build of the committed tree.
- After the commit those files move back into unity blobs. UAT then recompiles and re-links `LyraGame.exe` through UBA, and hits the loop above (`Saved/Playtests/package-20261030-204911.log`).
- Order: commit → `Build.bat LyraGame ... -NoUBA -MaxParallelActions=4` on the clean tree (and `LyraEditor` the same way) → `py Scripts/package_playtest.py`. UAT then finds both targets up to date.

### The packaged game target compiles the automation tests: editor-only engine APIs break the package

**Problem:** US-100's first `package_playtest.py` failed at UAT's `LyraGame` compile (`Saved/Playtests/package-20261029-130812.log`): `MordecaiTestMapTests.cpp(888): error C2039: 'IsUsingExternalActors': is not a member of 'ULevel'`. The editor build and `py Scripts/run_tests.py` (727/727) had both passed.

**Root cause:** `Source/LyraGame/Tests/` is part of the `LyraGame` module, which the packaged (non-editor) Development target builds too, because automation tests exist outside Shipping. `ULevel::IsUsingExternalActors()` is declared inside `#if WITH_EDITOR` in `Level.h`, so it exists only in editor builds. The `LyraEditor` compile that Step 4 runs cannot catch this.

**Fix:** Put any editor-only engine call in a test under `#if WITH_EDITOR` (most of `ULevel`'s and `AActor`'s editor helpers, `GetActorLabel`, asset-registry editor data). To check before packaging, also build the game target: `Build.bat LyraGame Win64 Development -Project=... -WaitMutex -FromMsBuild`. It takes about a minute when the editor build is current, compared with a failed 3-minute UAT run.

### Unity builds leak file-scope `using namespace` across test cpp files

**Problem:** Adding a new automation test file with a file-scope `using namespace MyNewTestHelpers;` broke compilation of an *unrelated, untouched* test file (`error C2668: ambiguous call to overloaded function` for helper names like `MakeWidget`/`MakeDef` that exist in several test-helper namespaces).

**Root cause:** LyraGame compiles with Unity builds — multiple `.cpp` files under `Source/LyraGame/Tests/` are concatenated into one translation unit. Every file-scope `using namespace` directive from earlier files in the unity blob leaks into later files. Two helper namespaces both exposing `MakeWidget()` become ambiguous in any file compiled after both.

**Fix:** In test files, never put `using namespace XyzTestHelpers;` at file scope. Put the using-directive *inside each `RunTest` function body* (function-scope using does not leak), or fully qualify the helper calls. Also give the helper namespace a unique per-file name.

### TWeakObjectPtr assignment needs the complete type, even in a helper header

**Problem:** `WeakObjectPtrTemplates.h ... error C2679: binary '=': no operator found which takes a right-hand operand of type 'AMyActor *'` from a UHT-generated test-helper header that only forward-declared the actor.

**Root cause:** Assigning `TWeakObjectPtr<T> = T*` requires `T` to be a complete type (the conversion goes through `UObject*`). A forward declaration compiles the member fine but fails at the assignment site.

**Fix:** Include the actor's real header in any header whose inline functions assign into a `TWeakObjectPtr` of it.

### Restoring source files with `Copy-Item` keeps their old timestamps: UBT says "Target is up to date" and you test a stale binary

**Problem:** To prove a Tier 2 check red, the fix was parked in a scratch folder, HEAD's files were restored and built, and then the fix was copied back with `Copy-Item`. The next `Build.bat` printed `Target is up to date`, so the editor still ran the UNFIXED code.

**Root cause:** `Copy-Item` (and `cp -p`, robocopy by default) keeps the source file's `LastWriteTime`. The parked copies were older than the object files from the intermediate build, and UBT's dependency check compares timestamps.

**Fix:** After copying sources back, touch them (`(Get-Item $f).LastWriteTime = Get-Date`), or use `git stash` / `git stash pop`, which write fresh files. Distrust `Target is up to date` right after you swapped sources. Also, Live Coding blocks `Build.bat` while an editor is open (`Unable to build while Live Coding is active`), and `run_pie_verify.py` leaves the editor running: close it before you build.
