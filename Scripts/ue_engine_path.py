#!/usr/bin/env python3
"""Resolve the local Unreal Engine root directory for Project Mordecai.

Lookup order:
  1. MORDECAI_ENGINE_DIR environment variable (when set and existing).
  2. Sibling <repo_parent>/UnrealEngine (laptop layout: Documents/Gamedev/UnrealEngine).
  3. Windows registry HKCU\\Software\\Epic Games\\Unreal Engine\\Builds\\<EngineAssociation>
     read from ProjectMordecai.uproject (PC2 layout: D:\\UnrealEngine).
  4. ~/Documents/Gamedev/UnrealEngine (legacy fallback when existing).
  5. Default sibling <repo_parent>/UnrealEngine.
"""

import json
import os


def _read_engine_association(uproject_path):
    try:
        with open(uproject_path, encoding="utf-8-sig") as f:
            data = json.load(f)
        assoc = data.get("EngineAssociation")
        return assoc.strip() if isinstance(assoc, str) and assoc.strip() else None
    except (OSError, ValueError, TypeError):
        return None


def _lookup_windows_build_registry(association):
    if not association:
        return None
    try:
        import winreg  # Windows-only stdlib module
    except ImportError:
        return None
    try:
        with winreg.OpenKey(
            winreg.HKEY_CURRENT_USER,
            r"Software\Epic Games\Unreal Engine\Builds",
        ) as key:
            value, _ = winreg.QueryValueEx(key, association)
            if isinstance(value, str) and value.strip():
                return os.path.normpath(value.strip())
    except OSError:
        return None
    return None


def resolve_engine_dir(
    project_root,
    *,
    env=None,
    path_exists=os.path.isdir,
    registry_lookup=_lookup_windows_build_registry,
):
    env_map = os.environ if env is None else env
    override = env_map.get("MORDECAI_ENGINE_DIR")
    if override and path_exists(override):
        return os.path.normpath(override)

    sibling = os.path.join(os.path.dirname(os.path.abspath(project_root)), "UnrealEngine")
    if path_exists(sibling):
        return os.path.normpath(sibling)

    uproject = os.path.join(project_root, "ProjectMordecai.uproject")
    assoc = _read_engine_association(uproject)
    if assoc:
        reg_path = registry_lookup(assoc)
        if reg_path and path_exists(reg_path):
            return os.path.normpath(reg_path)

    home_gamedev = os.path.join(os.path.expanduser("~"), "Documents", "Gamedev", "UnrealEngine")
    if path_exists(home_gamedev):
        return os.path.normpath(home_gamedev)

    return os.path.normpath(sibling)
