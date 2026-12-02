"""Compatibility helpers for Pillow APIs used by Mordecai tooling."""


def flattened_image_data(image):
    """Return flattened pixels on Pillow versions before and after 12.1."""
    get_flattened_data = getattr(image, "get_flattened_data", None)
    if get_flattened_data is not None:
        return get_flattened_data()
    return image.getdata()
