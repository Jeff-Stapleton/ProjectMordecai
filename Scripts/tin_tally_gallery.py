#!/usr/bin/env python3
"""Packaged Tin Tally visual-gallery capture and comparison harness."""

import argparse
import datetime
import json
import os
import subprocess
import time

from PIL import Image, ImageChops, ImageFilter, ImageOps, ImageStat

import playtest_boot
import capture_dpi
from pillow_compat import flattened_image_data


FOUNDATION_COMPONENTS = ("Plate", "Tag", "Keycap", "Tally", "Glyphs")
HUD_COMPONENTS = (
    "HUDLayout",
    "GaugePlate",
    "Bar",
    "SpellSlot",
    "InteractPrompt",
    "LoadoutPlate",
    "StatusChip",
    "CombatCallout",
)
WORLD_LABEL_COMPONENTS = (
    "EnemyTag",
    "DamageNumber",
    "PickupLabel",
)
# Full-card two-slice layout inside one 1920x1080 capture so every row of each
# world-label preview card is rendered and compared (EnemyTag 960x1266,
# DamageNumber 960x1586, PickupLabel 960x1124). Each entry is [x, y, w, h].
WORLD_LABEL_STITCH_RECTS = {
    "EnemyTag": [[0, 0, 960, 686], [960, 0, 960, 580]],
    "DamageNumber": [[0, 0, 960, 870], [960, 0, 960, 716]],
    "PickupLabel": [[0, 0, 960, 700], [960, 0, 960, 424]],
}
# Real Plate pixels on each world-label sheet (no synthetic Plate cutouts):
#   EnemyTag:     (12, 315) is the Plate caption strip between Sections 1 and 2.
#   DamageNumber: (12, 12)  is the outer 24px Plate margin around the sheet.
#   PickupLabel:  (12, 325) is the Plate caption strip between Scenes A and B.
WORLD_LABEL_PLATE_PROBES = {
    "enemytag": (12, 315),
    "damagenumber": (12, 12),
    "pickuplabel": (12, 325),
}
GALLERY_COMPONENTS = FOUNDATION_COMPONENTS + HUD_COMPONENTS + WORLD_LABEL_COMPONENTS
THEMES = ("diorama", "high-contrast")
CAPTURE_SIZE = (1920, 1080)
REFERENCE_CROP_SIZE = (960, 720)
MIN_FOREGROUND_IOU = 0.08
MAX_BBOX_EDGE_DELTA = 0.20
MIN_EDGE_GRID_SIMILARITY = 0.28
MIN_TEXT_ROW_SIMILARITY = 0.15
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REFERENCE_SHOTS_DIR = os.path.join(
    ROOT, "Design", "TinTally", "ds", "build", "shots"
)
TOKENS_PATH = os.path.join(
    ROOT, "Design", "TinTally", "ds", "project", "tokens.json"
)
TEXT_BANDS = {
    "plate": ((18, 54), (60, 292), (324, 354), (386, 442), (478, 620)),
    "tag": ((18, 54), (252, 308), (326, 358), (390, 450), (470, 570), (620, 680)),
    "keycap": ((18, 54), (68, 108), (182, 250), (288, 326), (388, 418), (478, 508), (526, 558), (582, 620)),
    "tally": ((18, 54), (70, 112), (124, 238), (270, 304), (314, 510), (536, 570), (586, 692)),
    "glyphs": ((18, 54), (174, 208), (328, 362), (482, 516), (636, 670), (682, 718)),
}
# Chrome and Slate rasterize the same font, large solid regions, and the
# screen-pixel hatch material differently, especially in High Contrast. These
# per-sheet floors preserve a meaningful edge/text gate without pretending the
# renderers have one global density.
# They are intentionally above the retained round-two Tally fixture
# (edge-grid 0.3376, text-row 0.2362), which Tally/Diorama must reject.
TEXT_EDGE_THRESHOLDS = {
    ("plate", "diorama"): (0.32, 0.30),
    ("plate", "high-contrast"): (0.28, 0.30),
    ("tag", "diorama"): (0.38, 0.28),
    ("tag", "high-contrast"): (0.32, 0.26),
    ("keycap", "diorama"): (0.39, 0.19),
    ("keycap", "high-contrast"): (0.31, 0.18),
    ("tally", "diorama"): (0.34, 0.25),
    ("tally", "high-contrast"): (0.28, 0.22),
    ("glyphs", "diorama"): (0.36, 0.16),
    ("glyphs", "high-contrast"): (0.32, 0.15),
}
LOCALIZED_REGIONS = {
    "tally": {
        "captions": ((40, 190, 304, 320), (344, 190, 608, 320), (648, 190, 912, 320)),
        "rarity": ((344, 108, 608, 174),),
        "seal_throbber": ((648, 108, 912, 174),),
        "anatomy": ((24, 402, 354, 602),),
    },
    "keycap": {
        "wide_keys": ((330, 108, 836, 166),),
        "mouse": ((40, 174, 286, 224),),
        "gamepad_spacing": ((228, 332, 748, 430),),
        "state_headers": ((140, 578, 902, 620),),
    },
    "glyphs": {
        "tile_chips": ((24, 56, 936, 558),),
        "labels": (
            (24, 116, 936, 148),
            (24, 216, 936, 248),
            (24, 316, 936, 348),
            (24, 416, 936, 448),
            (24, 516, 936, 548),
        ),
    },
    "enemytag": {
        "row1_basic": ((16, 16, 304, 272),),
        "row1_elite": ((336, 16, 624, 272),),
        "row1_miniboss": ((656, 16, 944, 272),),
        "row2_summon": ((16, 359, 304, 616),),
        "row2_night": ((336, 359, 624, 616),),
        "row2_broken": ((656, 359, 944, 616),),
        "row3_down": ((16, 702, 304, 970),),
        "row3_low_hp": ((336, 702, 624, 970),),
        "row3_far": ((656, 702, 944, 970),),
        "specband": ((0, 1020, 960, 1266),),
    },
    "damagenumber": {
        "ctx_left": ((32, 74, 472, 388),),
        "ctx_right": ((488, 74, 928, 388),),
        "type_c12": ((32, 530, 248, 862),),
        "type_c34": ((256, 530, 476, 862),),
        "type_c56": ((484, 530, 704, 862),),
        "type_c78": ((712, 530, 928, 862),),
        "mod_std": ((32, 918, 248, 1322),),
        "mod_crit": ((256, 918, 476, 1322),),
        "mod_blk": ((484, 918, 704, 1322),),
        "mod_heal": ((712, 918, 928, 1322),),
        "specband": ((0, 1340, 960, 1586),),
    },
    "pickuplabel": {
        "light_near": ((16, 16, 472, 284),),
        "light_focus": ((488, 16, 944, 284),),
        "night_near": ((16, 366, 472, 634),),
        "night_unid": ((488, 366, 944, 634),),
        "far_b1": ((28, 712, 174, 810),),
        "far_b2": ((178, 712, 326, 810),),
        "far_b3": ((330, 712, 478, 810),),
        "far_b4": ((482, 712, 630, 810),),
        "far_b5": ((634, 712, 782, 810),),
        "far_b6": ((786, 712, 932, 810),),
        "specband": ((0, 874, 960, 1124),),
    },
}
# Localized comparisons use 12 px density cells combining edge-map (0.7) and
# foreground-mask (0.3) overlap, plus an edge-similarity floor (0.5 * threshold)
# so a blanked-out badge or missing column on a non-plate backdrop cannot pass
# on foreground mask alone. Per-region floors are tuned per showcase area
# (generally 0.28 for component scenes/columns, 0.20 for dense prose spec bands
# and gamepad spacing, and 0.18 for sparse tally rarity rows).
LOCALIZED_MIN_SCORE = {
    "tally": {
        "captions": 0.28,
        "rarity": 0.18,
        "seal_throbber": 0.28,
        "anatomy": 0.28,
    },
    "keycap": {
        "wide_keys": 0.52,
        "mouse": 0.35,
        "gamepad_spacing": 0.20,
        "state_headers": 0.28,
    },
    "glyphs": {
        "tile_chips": 0.60,
        "labels": 0.60,
    },
    "enemytag": {
        "row1_basic": 0.28,
        "row1_elite": 0.28,
        "row1_miniboss": 0.28,
        "row2_summon": 0.28,
        "row2_night": 0.28,
        "row2_broken": 0.28,
        "row3_down": 0.28,
        "row3_low_hp": 0.28,
        "row3_far": 0.28,
        "specband": 0.20,
    },
    "damagenumber": {
        "ctx_left": 0.28,
        "ctx_right": 0.28,
        "type_c12": 0.28,
        "type_c34": 0.28,
        "type_c56": 0.28,
        "type_c78": 0.28,
        "mod_std": 0.28,
        "mod_crit": 0.28,
        "mod_blk": 0.28,
        "mod_heal": 0.28,
        "specband": 0.20,
    },
    "pickuplabel": {
        "light_near": 0.28,
        "light_focus": 0.28,
        "night_near": 0.28,
        "night_unid": 0.28,
        "far_b1": 0.28,
        "far_b2": 0.28,
        "far_b3": 0.28,
        "far_b4": 0.28,
        "far_b5": 0.28,
        "far_b6": 0.28,
        "specband": 0.20,
    },
}


def make_capture_metadata(component, theme, state, build_info, crop_rect):
    """Return deterministic capture metadata for one gallery frame."""
    return {
        "schema": 1,
        "component": component,
        "theme": theme,
        "state": state,
        "commit": build_info.get("commit"),
        "package_built_at": build_info.get("built_at"),
        "resolution": list(CAPTURE_SIZE),
        "crop_rect": list(crop_rect),
    }


def validate_capture(
    image_path,
    metadata,
    build_info,
    expected_theme,
    expected_component=None,
    expected_state="sheet",
):
    """Return a list of rejection reasons; an empty list means valid."""
    reasons = []
    if not os.path.isfile(image_path):
        return [f"capture is missing: {image_path}"]
    try:
        with Image.open(image_path) as source:
            image = source.convert("RGB")
    except (OSError, ValueError) as exc:
        return [f"capture is unreadable: {exc}"]

    if image.size != CAPTURE_SIZE:
        reasons.append(
            f"capture image size must be 1920x1080; got {image.size[0]}x{image.size[1]}"
        )
    if metadata.get("resolution") != list(CAPTURE_SIZE):
        reasons.append(
            f"capture metadata must be 1920x1080; got {metadata.get('resolution')}"
        )
    if metadata.get("theme") != expected_theme:
        reasons.append(
            f"theme mismatch: expected {expected_theme}, got {metadata.get('theme')}"
        )
    if (
        expected_component
        and str(metadata.get("component", "")).casefold()
        != expected_component.casefold()
    ):
        reasons.append(
            "component mismatch: "
            f"expected {expected_component}, got {metadata.get('component')}"
        )
    if metadata.get("state") != expected_state:
        reasons.append(
            f"state mismatch: expected {expected_state}, got {metadata.get('state')}"
        )
    if metadata.get("commit") != build_info.get("commit"):
        reasons.append(
            f"stale capture commit {metadata.get('commit')} != {build_info.get('commit')}"
        )
    if build_info.get("dirty"):
        reasons.append("package metadata says dirty=true")
    if not metadata.get("build_stamp"):
        reasons.append("capture metadata has no game build stamp")
    if metadata.get("package_built_at") != build_info.get("built_at"):
        reasons.append(
            "capture package timestamp does not match the clean package metadata"
        )

    extrema = image.getextrema()
    if all(channel[1] <= 2 for channel in extrema):
        reasons.append("capture is black")
    if image.size == CAPTURE_SIZE:
        expected_plate = _theme_plate_rgb(expected_theme)
        component = (expected_component or metadata.get("component", "")).lower()
        if component == "hudlayout":
            sample_point = (477, 107)
        elif component in WORLD_LABEL_PLATE_PROBES:
            sample_point = WORLD_LABEL_PLATE_PROBES[component]
        else:
            sample_point = (CAPTURE_SIZE[0] - 490, 120 + 710)
        sample = image.getpixel(sample_point)
        if max(abs(sample[index] - expected_plate[index]) for index in range(3)) > 12:
            reasons.append(
                "sheet plate pixel does not match the resolved "
                f"{expected_theme} plate token at {sample_point}: got {sample}, expected {expected_plate}"
            )
    return reasons


def _theme_plate_rgb(theme):
    return _theme_token_rgb("plate", theme)


def _theme_token_rgb(name, theme):
    data = _load_json(TOKENS_PATH)
    token_value = next(
        token["value"]
        for token in data["color"]["tokens"]
        if token["name"] == name
    )
    value = token_value[theme] if isinstance(token_value, dict) else token_value
    value = value.lstrip("#")
    return tuple(int(value[index:index + 2], 16) for index in (0, 2, 4))


def _background_color(image):
    width, height = image.size
    points = (
        (0, 0),
        (width - 1, 0),
        (0, height - 1),
        (width - 1, height - 1),
        (min(8, width - 1), min(8, height - 1)),
        (max(0, width - 9), min(8, height - 1)),
    )
    samples = [image.getpixel(point) for point in points]
    return tuple(sorted(pixel[channel] for pixel in samples)[len(samples) // 2] for channel in range(3))


def _foreground_mask(image):
    """Segment non-sheet pixels and close only one-pixel antialias gaps."""
    rgb = image.convert("RGB")
    background = _background_color(rgb)
    mask = Image.new("L", rgb.size)
    mask.putdata([
        255
        if max(abs(pixel[channel] - background[channel]) for channel in range(3)) >= 18
        else 0
        for pixel in flattened_image_data(rgb)
    ])
    return mask.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.MinFilter(3))


def _mask_pixels(mask):
    return mask.histogram()[255]


def _edge_mask(image):
    edges = ImageOps.grayscale(image).filter(ImageFilter.FIND_EDGES)
    return edges.point(lambda pixel: 255 if pixel >= 24 else 0)


def _density_overlap(reference_values, capture_values):
    union = sum(max(reference, capture) for reference, capture in zip(reference_values, capture_values))
    if union <= 1e-9:
        return 1.0
    return (
        sum(min(reference, capture) for reference, capture in zip(reference_values, capture_values))
        / union
    )


def _grid_density(mask, columns=48, rows=36):
    width, height = mask.size
    pixels = mask.load()
    values = []
    for row in range(rows):
        y0, y1 = row * height // rows, (row + 1) * height // rows
        for column in range(columns):
            x0, x1 = column * width // columns, (column + 1) * width // columns
            area = max(1, (x1 - x0) * (y1 - y0))
            values.append(
                sum(
                    pixels[x, y] > 0
                    for y in range(y0, y1)
                    for x in range(x0, x1)
                )
                / area
            )
    return values


def _text_row_density(mask, bands):
    width = mask.width
    pixels = mask.load()
    values = []
    for y0, y1 in bands:
        for y in range(max(0, y0), min(mask.height, y1)):
            values.append(sum(pixels[x, y] > 0 for x in range(width)) / width)
    return values


def _comparison_thresholds(component=None, theme=None):
    edge_grid, text_row = TEXT_EDGE_THRESHOLDS.get(
        (component, theme),
        (MIN_EDGE_GRID_SIMILARITY, MIN_TEXT_ROW_SIMILARITY),
    )
    return {
        "min_foreground_iou": MIN_FOREGROUND_IOU,
        "max_bbox_edge_delta": MAX_BBOX_EDGE_DELTA,
        "edge_grid": edge_grid,
        "text_row": text_row,
    }


def _bbox_edge_delta(reference_box, capture_box, size):
    if reference_box is None and capture_box is None:
        return 0.0
    if reference_box is None or capture_box is None:
        return 1.0
    width, height = size
    return max(
        abs(reference_box[index] - capture_box[index])
        / (width if index % 2 == 0 else height)
        for index in range(4)
    )


def _localized_region_metrics(reference_edges, capture_edges, ref_mask, cap_mask, component):
    """Compare canonical component regions without allowing cross-region credit."""
    region_thresholds = LOCALIZED_MIN_SCORE.get(component)
    if region_thresholds is None:
        return {}
    results = {}
    for name, rectangles in LOCALIZED_REGIONS[component].items():
        threshold = region_thresholds[name]
        reference_edge_values = []
        capture_edge_values = []
        reference_foreground_values = []
        capture_foreground_values = []
        for rectangle in rectangles:
            width = max(1, rectangle[2] - rectangle[0])
            height = max(1, rectangle[3] - rectangle[1])
            columns = max(1, width // 12)
            rows = max(1, height // 12)
            reference_edge_values.extend(
                _grid_density(reference_edges.crop(rectangle), columns, rows)
            )
            capture_edge_values.extend(
                _grid_density(capture_edges.crop(rectangle), columns, rows)
            )
            reference_foreground_values.extend(
                _grid_density(ref_mask.crop(rectangle), columns, rows)
            )
            capture_foreground_values.extend(
                _grid_density(cap_mask.crop(rectangle), columns, rows)
            )
        edge_similarity = _density_overlap(
            reference_edge_values, capture_edge_values
        )
        foreground_similarity = _density_overlap(
            reference_foreground_values, capture_foreground_values
        )
        score = 0.7 * edge_similarity + 0.3 * foreground_similarity
        min_edge = 0.5 * threshold
        results[name] = {
            "score": score,
            "edge_similarity": edge_similarity,
            "foreground_similarity": foreground_similarity,
            "threshold": threshold,
            "min_edge_similarity": min_edge,
            "passed": score >= threshold and edge_similarity >= min_edge,
        }
    return results


def reference_path(component, theme):
    return os.path.join(REFERENCE_SHOTS_DIR, f"{component}.{theme}.png")


def _plate_hatch_metrics(reference, capture):
    if reference.size != REFERENCE_CROP_SIZE or capture.size != REFERENCE_CROP_SIZE:
        return None
    region_box = (28, 66, 74, 290)

    def measure(image):
        region = image.convert("L").crop(region_box)
        mean_luminance = ImageStat.Stat(region).mean[0]
        pixels = region.load()
        period_errors = {}
        for lag in range(12, 21):
            difference = sum(
                abs(pixels[x, y] - pixels[x - lag, y])
                for y in range(region.height)
                for x in range(lag, region.width)
            )
            period_errors[lag] = (
                difference / ((region.width - lag) * region.height)
            )
        dominant_period = min(period_errors, key=period_errors.get)
        return mean_luminance, dominant_period

    reference_luminance, _ = measure(reference)
    capture_luminance, capture_period = measure(capture)
    luminance_delta = abs(reference_luminance - capture_luminance)
    passed = luminance_delta <= 40.0 and 15 <= capture_period <= 17
    return {
        "region": list(region_box),
        "reference_mean_luminance": reference_luminance,
        "capture_mean_luminance": capture_luminance,
        "mean_luminance_delta": luminance_delta,
        "dominant_period_px": capture_period,
        "max_mean_luminance_delta": 40.0,
        "expected_period_px": 16,
        "period_tolerance_px": 1,
        "passed": passed,
    }


def compare_images(reference_path, capture_path, output_dir, stem):
    """Compare foreground geometry without resizing either design-pixel image.

    Acceptance requires foreground-mask IoU >= 0.08 and every foreground
    bounding-box edge within 20% of the reference viewport, plus the documented
    per-sheet edge-grid and text-row floors. The IoU tolerance allows
    browser/Slate font rasterization differences; the other gates reject the
    former stretched, all-caps, and structurally incomplete fixtures.
    """
    os.makedirs(output_dir, exist_ok=True)
    safe_stem = stem.replace("/", "_").replace("\\", "_")
    normalized_stem = safe_stem.lower().replace(".", "-")
    component = normalized_stem.split("-")[0]
    theme = "high-contrast" if "high-contrast" in normalized_stem else "diorama"
    thresholds = _comparison_thresholds(component, theme)
    reference_crop_path = os.path.join(
        output_dir, f"{safe_stem}-reference-crop.png"
    )
    side_path = os.path.join(output_dir, f"{safe_stem}-side-by-side.png")
    diff_path = os.path.join(output_dir, f"{safe_stem}-diff.png")
    try:
        with (
            Image.open(reference_path) as ref_source,
            Image.open(capture_path) as cap_source,
        ):
            reference = ref_source.convert("RGB")
            capture = cap_source.convert("RGB")
    except (OSError, ValueError) as exc:
        return {
            "passed": False,
            "reason": f"comparison input is missing or unreadable: {exc}",
            "foreground_iou": 0.0,
            "bbox_edge_delta": 1.0,
            "edge_grid_similarity": 0.0,
            "text_row_similarity": 0.0,
            "foreground_pixels": {"reference": 0, "capture": 0},
            "reference_crop": reference_crop_path,
            "side_by_side": side_path,
            "diff": diff_path,
            "thresholds": thresholds,
        }

    if component not in {c.lower() for c in WORLD_LABEL_COMPONENTS}:
        if reference.width >= capture.width and reference.height >= capture.height:
            reference = reference.crop((0, 0, capture.width, capture.height))
    size_matches = reference.size == capture.size
    if not size_matches:
        return {
            "passed": False,
            "reason": (
                f"design-pixel size mismatch: reference {reference.size}, "
                f"capture {capture.size}; images are never resized"
            ),
            "foreground_iou": 0.0,
            "bbox_edge_delta": 1.0,
            "edge_grid_similarity": 0.0,
            "text_row_similarity": 0.0,
            "foreground_pixels": {"reference": 0, "capture": 0},
            "reference_crop": reference_crop_path,
            "side_by_side": side_path,
            "diff": diff_path,
            "thresholds": thresholds,
        }

    reference.save(reference_crop_path)
    ref_mask = _foreground_mask(reference)
    cap_mask = _foreground_mask(capture)
    intersection = ImageChops.multiply(ref_mask, cap_mask)
    union = ImageChops.lighter(ref_mask, cap_mask)
    intersection_pixels = _mask_pixels(intersection)
    union_pixels = _mask_pixels(union)
    foreground_iou = (
        intersection_pixels / union_pixels if union_pixels else 1.0
    )
    ref_box = ref_mask.getbbox()
    cap_box = cap_mask.getbbox()
    bbox_delta = _bbox_edge_delta(ref_box, cap_box, reference.size)
    reference_edges = _edge_mask(reference)
    capture_edges = _edge_mask(capture)
    edge_grid_similarity = _density_overlap(
        _grid_density(reference_edges),
        _grid_density(capture_edges),
    )
    text_bands = TEXT_BANDS.get(component, ((0, reference.height),))
    text_row_similarity = _density_overlap(
        _text_row_density(reference_edges, text_bands),
        _text_row_density(capture_edges, text_bands),
    )
    localized_regions = _localized_region_metrics(
        reference_edges,
        capture_edges,
        ref_mask,
        cap_mask,
        component,
    )
    localized_passed = all(
        region["passed"] for region in localized_regions.values()
    )
    hatch_metrics = (
        _plate_hatch_metrics(reference, capture)
        if component == "plate"
        else None
    )
    hatch_passed = hatch_metrics is None or hatch_metrics["passed"]
    foreground_pixels = {
        "reference": _mask_pixels(ref_mask),
        "capture": _mask_pixels(cap_mask),
    }
    appearance_delta = (
        max(ImageStat.Stat(ImageChops.difference(reference, capture)).mean) / 255.0
    )
    both_uniform_but_different = (
        union_pixels == 0 and appearance_delta > 0.10
    )
    geometry_score = (
        0.65 * foreground_iou + 0.35 * (1.0 - bbox_delta)
    )
    passed = (
        foreground_iou >= thresholds["min_foreground_iou"]
        and bbox_delta <= thresholds["max_bbox_edge_delta"]
        and edge_grid_similarity >= thresholds["edge_grid"]
        and text_row_similarity >= thresholds["text_row"]
        and localized_passed
        and hatch_passed
        and not both_uniform_but_different
    )

    difference = ImageChops.difference(reference, capture)
    difference.save(diff_path)
    side = Image.new("RGB", (reference.width * 2, reference.height))
    side.paste(reference, (0, 0))
    side.paste(capture, (reference.width, 0))
    side.save(side_path)
    localized_summary = ", ".join(
        f"{name} {region['score']:.4f}/{region['threshold']:.4f}"
        for name, region in localized_regions.items()
    )
    hatch_summary = (
        "not applicable"
        if hatch_metrics is None
        else (
            f"luminance delta {hatch_metrics['mean_luminance_delta']:.2f}/"
            f"{hatch_metrics['max_mean_luminance_delta']:.2f}, period "
            f"{hatch_metrics['dominant_period_px']} px/"
            f"{hatch_metrics['expected_period_px']}±"
            f"{hatch_metrics['period_tolerance_px']} px"
        )
    )
    reason = (
        "foreground geometry is within tolerance"
        if passed
        else (
            "geometrically, text/edge, or localized-region divergent "
            f"(foreground IoU {foreground_iou:.4f}, "
            f"bbox edge delta {bbox_delta:.4f}, "
            f"edge-grid {edge_grid_similarity:.4f}, "
            f"text-row {text_row_similarity:.4f}; require IoU >= "
            f"{thresholds['min_foreground_iou']:.4f}, bbox delta <= "
            f"{thresholds['max_bbox_edge_delta']:.4f}, edge-grid >= "
            f"{thresholds['edge_grid']:.4f}, and text-row >= "
            f"{thresholds['text_row']:.4f}; localized: "
            f"{localized_summary or 'not applicable'}; hatch: {hatch_summary})"
        )
    )
    return {
        "passed": passed,
        "reason": reason,
        "geometry_score": geometry_score,
        "foreground_iou": foreground_iou,
        "bbox_edge_delta": bbox_delta,
        "edge_grid_similarity": edge_grid_similarity,
        "text_row_similarity": text_row_similarity,
        "localized_regions": localized_regions,
        "hatch_region": hatch_metrics,
        "foreground_pixels": foreground_pixels,
        "reference_bbox": list(ref_box) if ref_box else None,
        "capture_bbox": list(cap_box) if cap_box else None,
        "appearance_delta": appearance_delta,
        "reference_crop": reference_crop_path,
        "side_by_side": side_path,
        "diff": diff_path,
        "thresholds": thresholds,
    }


def compare_sweeps(baseline_summary, final_summary, baseline=None, current=None, commit=None):
    """Report every script/check PASS-to-FAIL transition with provenance."""
    def rows(summary):
        return {
            row.get("script"): row.get("result")
            for row in summary.get("rows", [])
            if row.get("script")
        }

    def checks(summary):
        result = {}
        for row in summary.get("tier4", []):
            script = row.get("script")
            if not script:
                continue
            inline = row.get("checks")
            if isinstance(inline, dict):
                for check, status in inline.items():
                    result[f"{script}:{check}"] = status
                continue
            if isinstance(inline, list):
                for item in inline:
                    if isinstance(item, dict) and item.get("name"):
                        result[f"{script}:{item['name']}"] = item.get("status")
                continue
            run_dir = row.get("run_dir")
            if run_dir:
                report_path = os.path.join(run_dir, "report.json")
                if os.path.isfile(report_path):
                    try:
                        with open(report_path, encoding="utf-8") as handle:
                            report = json.load(handle)
                        for item in report.get("checks") or ():
                            if isinstance(item, dict) and item.get("name"):
                                result[f"{script}:{item['name']}"] = item.get("status")
                    except (OSError, ValueError):
                        pass
        return result

    baseline_rows, final_rows = rows(baseline_summary), rows(final_summary)
    baseline_checks, final_checks = checks(baseline_summary), checks(final_summary)
    default_baseline = (
        baseline_summary.get("run_dir")
        or baseline_summary.get("summary_dir")
        or baseline_summary.get("baseline", "")
    )
    default_current = (
        final_summary.get("run_dir")
        or final_summary.get("summary_dir")
        or final_summary.get("current", "")
    )
    default_commit = (
        final_summary.get("commit")
        or (final_summary.get("build") or {}).get("commit", "")
    )
    passing_statuses = {"PASS", "WARN"}
    return {
        "baseline": baseline if baseline is not None else default_baseline,
        "current": current if current is not None else default_current,
        "commit": commit if commit is not None else default_commit,
        "script_pass_to_fail": sorted(
            key
            for key, status in baseline_rows.items()
            if status in passing_statuses and final_rows.get(key) not in passing_statuses
        ),
        "check_pass_to_fail": sorted(
            key
            for key, status in baseline_checks.items()
            if status in passing_statuses and final_checks.get(key) not in passing_statuses
        ),
    }


def analyze_status_chip_pip_intrusion(crop_path, theme):
    """Reject pip-coloured pixels inside known fixture duration boxes."""
    fixtures = (
        {
            "name": "Frostbitten",
            "origin": (498, 178),
            "pip_token": "dmg-frost",
            "duration_width": 38,
        },
        {
            "name": "Shocked compact",
            "origin": (498, 260),
            "pip_token": "dmg-lightning",
            "duration_width": 38,
        },
    )
    try:
        with Image.open(crop_path) as source:
            image = source.convert("RGB")
    except (OSError, ValueError) as exc:
        return {
            "passed": False,
            "reason": f"status-chip pip analysis input is unreadable: {exc}",
            "fixtures": [],
        }

    plate = _theme_token_rgb("plate", theme)
    ink = _theme_token_rgb("ink", theme)
    lip = _theme_token_rgb("lip", theme)

    def close_to(pixel, color, tolerance=12):
        return max(abs(pixel[index] - color[index]) for index in range(3)) <= tolerance

    results = []
    for fixture in fixtures:
        origin_x, origin_y = fixture["origin"]
        body_right = None
        # The fixture gives every chip a 360px host. Find the rendered body's
        # right edge from columns containing its plate/outline, not from C++
        # width constants, so this analysis follows the actual gallery pixels.
        for x in range(origin_x, min(image.width, origin_x + 360)):
            body_pixels = sum(
                close_to(image.getpixel((x, y)), plate)
                or close_to(image.getpixel((x, y)), ink)
                or close_to(image.getpixel((x, y)), lip)
                for y in range(origin_y, min(image.height, origin_y + 36))
            )
            if body_pixels >= 3:
                body_right = x + 1
        if body_right is None:
            results.append({
                "name": fixture["name"],
                "passed": False,
                "reason": "could not locate chip body right edge",
            })
            continue

        duration_right = body_right - 8
        duration_left = duration_right - fixture["duration_width"]
        pip_color = _theme_token_rgb(fixture["pip_token"], theme)
        pip_pixels = []
        for y in range(origin_y + 4, min(image.height, origin_y + 32)):
            for x in range(max(0, duration_left), min(image.width, duration_right)):
                if close_to(image.getpixel((x, y)), pip_color, tolerance=24):
                    pip_pixels.append((x, y))
        results.append({
            "name": fixture["name"],
            "passed": not pip_pixels,
            "body_right": body_right,
            "duration_box": [
                duration_left, origin_y + 4, duration_right, origin_y + 32
            ],
            "pip_coloured_pixel_count": len(pip_pixels),
            "first_pip_coloured_pixel": list(pip_pixels[0]) if pip_pixels else None,
        })

    passed = all(result["passed"] for result in results)
    return {
        "passed": passed,
        "reason": (
            "no pip-coloured pixels enter either duration text box"
            if passed
            else "pip-coloured pixels enter a duration text box"
        ),
        "fixtures": results,
    }


def _load_json(path):
    with open(path, "r", encoding="utf-8-sig") as source:
        return json.load(source)


def _crop_capture(full_path, crop_path, crop_rect, stitch_rects=None):
    """Crop a single sheet rectangle or vertically stitch multi-slice full cards."""
    with Image.open(full_path) as image:
        rgb = image.convert("RGB")
        if stitch_rects:
            width = max(int(rect[2]) for rect in stitch_rects)
            total_height = sum(int(rect[3]) for rect in stitch_rects)
            stitched = Image.new("RGB", (width, total_height))
            cursor_y = 0
            for x, y, w, h in stitch_rects:
                x, y, w, h = int(x), int(y), int(w), int(h)
                tile = rgb.crop((x, y, x + w, y + h))
                stitched.paste(tile, (0, cursor_y))
                cursor_y += h
            stitched.save(crop_path)
            return
        rgb.crop(crop_rect).save(crop_path)


def _capture_one(exe, run_dir, build_info, component, theme, state):
    stem = (
        f"{component.lower()}-{theme}"
        if state == "sheet"
        else f"{component.lower()}-{theme}-{state}"
    )
    full_path = os.path.abspath(os.path.join(run_dir, f"{stem}-full.png"))
    metadata_path = os.path.splitext(full_path)[0] + ".json"
    log_path = os.path.abspath(os.path.join(run_dir, f"{stem}.log"))
    for stale_path in (full_path, metadata_path):
        try:
            os.remove(stale_path)
        except FileNotFoundError:
            pass
    game_args = [
        playtest_boot.MOVEMENT_TEST_MAP,
        "-game",
        "-unattended",
        "-windowed",
        "-ResX=1920",
        "-ResY=1080",
        "-ForceRes",
        "-NoSplash",
        f'-abslog="{log_path.replace(os.sep, "/")}"',
        "-TinTallyGallery",
        f"-TinTallyGalleryComponent={component}",
        f"-TinTallyGalleryTheme={theme}",
        f"-TinTallyGalleryState={state}",
        f"-TinTallyGalleryCommit={build_info['commit']}",
        f"-TinTallyGalleryBuiltAt={build_info['built_at']}",
        f'-TinTallyGalleryOutput="{full_path.replace(os.sep, "/")}"',
    ]
    process, job, _ = playtest_boot.launch_game(exe, game_args)
    preflight_problem = None
    try:
        deadline = time.time() + 90
        while time.time() < deadline and process.poll() is None:
            if os.path.isfile(full_path) and os.path.isfile(metadata_path):
                with Image.open(full_path) as captured:
                    capture_size = captured.size
                try:
                    if getattr(process, "pid", None):
                        capture_dpi.capture_preflight_for_process(
                            process.pid,
                            capture_size=capture_size,
                            viewport_size=CAPTURE_SIZE,
                            wait_s=2.0,
                            log=lambda message: print(f"[Gallery] {message}", flush=True),
                        )
                    else:  # Offline fake process: validate the produced frame directly.
                        capture_dpi.capture_preflight(
                            capture_size=capture_size,
                            client_size=capture_size,
                            monitor="offline fake",
                        )
                except capture_dpi.CapturePreflightError as error:
                    preflight_problem = str(error)
                break
            time.sleep(0.25)
        else:
            return {
                "component": component,
                "theme": theme,
                "passed": False,
                "reasons": ["gallery capture timed out or game exited"],
                "full": full_path,
                "log": log_path,
            }
    finally:
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
        if job:
            job.close()

    metadata = _load_json(metadata_path)
    reasons = validate_capture(
        full_path,
        metadata,
        build_info,
        theme,
        expected_component=component,
        expected_state=state,
    )
    if preflight_problem:
        reasons.insert(0, preflight_problem)
    crop_path = os.path.join(run_dir, f"{stem}-crop.png")
    if not reasons:
        stitch_rects = metadata.get("stitch_rects") or WORLD_LABEL_STITCH_RECTS.get(component)
        crop_rect = (
            (0, 0, 1920, 1080)
            if component == "HUDLayout"
            else (480, 120, 1440, 840)
        )
        _crop_capture(full_path, crop_path, crop_rect, stitch_rects=stitch_rects)
    return {
        "component": component,
        "theme": theme,
        "state": state,
        "passed": not reasons,
        "reasons": reasons,
        "full": full_path,
        "crop": crop_path,
        "metadata": metadata_path,
        "log": log_path,
    }


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--component", choices=GALLERY_COMPONENTS)
    parser.add_argument("--theme", choices=THEMES)
    parser.add_argument("--state", default="sheet")
    parser.add_argument("--run-dir")
    parser.add_argument("--compare-only", action="store_true")
    return parser.parse_args(argv)


def main(argv=None):
    dpi = capture_dpi.make_dpi_aware()
    print(f"[Gallery] Win32 harness DPI awareness: {dpi}", flush=True)
    args = parse_args(argv)
    exe = playtest_boot.DEFAULT_EXE
    freshness, exit_code = playtest_boot.gate(exe, allow_stale=False)
    if exit_code is not None:
        return exit_code
    build_info = freshness["build"]
    timestamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    run_dir = os.path.abspath(
        args.run_dir
        or os.path.join(playtest_boot.PLAYTESTS_DIR, f"{timestamp}-tin-tally-gallery")
    )
    os.makedirs(run_dir, exist_ok=True)
    components = (args.component,) if args.component else GALLERY_COMPONENTS
    themes = (args.theme,) if args.theme else THEMES
    results = []
    summary_path = os.path.join(run_dir, "summary.json")
    if args.compare_only:
        if not os.path.isfile(summary_path):
            print(f"[Gallery] missing prior summary for --compare-only: {summary_path}")
            return 2
        results = _load_json(summary_path).get("results", [])
        results = [
            result
            for result in results
            if result.get("component") in components and result.get("theme") in themes
        ]
    else:
        for component in components:
            for theme in themes:
                print(f"[Gallery] {component} / {theme}")
                results.append(
                    _capture_one(exe, run_dir, build_info, component, theme, args.state)
                )
    compare_dir = os.path.join(run_dir, "compare")
    for result in results:
        if not result.get("crop"):
            continue
        result["compare_failures"] = []
        if result.get("state", "sheet") != "sheet":
            result["passed"] = not result.get("reasons")
            continue
        comparison = compare_images(
            reference_path(result["component"], result["theme"]),
            result["crop"],
            compare_dir,
            f"{result['component'].lower()}-{result['theme']}",
        )
        result["comparison"] = comparison
        result["passed"] = not result.get("reasons") and comparison["passed"]
        if not comparison["passed"]:
            result["passed"] = False
            result["compare_failures"].append(comparison["reason"])
        if result["component"] == "StatusChip":
            pip_analysis = analyze_status_chip_pip_intrusion(
                result["crop"], result["theme"]
            )
            result["pip_duration_analysis"] = pip_analysis
            if not pip_analysis["passed"]:
                result["passed"] = False
                result["compare_failures"].append(pip_analysis["reason"])
    report = {
        "schema": 1,
        "commit": build_info.get("commit"),
        "dirty": build_info.get("dirty"),
        "run_dir": run_dir,
        "results": results,
        "passed": bool(results) and all(result["passed"] for result in results),
    }
    with open(summary_path, "w", encoding="utf-8") as target:
        json.dump(report, target, indent=2)
        target.write("\n")
    print(json.dumps(report, indent=2))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
