"""Version formats of the two BF1 elite resource exports and their applied Frosty profiles."""

import re

from gui.release_version import parse_version


# Frosty 1.0.6.3 persists the category in Patch/mods.json and includes it in
# ModInfo.Equals when reusing ModData. Both exporters set this exact category.
RELEASE_CATEGORY = "BF1BOT Elite Resources"
LEGACY_AI_MINIMUM = (1, 1, 0)
LEGACY_PLAYER_MINIMUM = (1, 2, 0)
_LEGACY_VERSION = re.compile(r"[0-9]{1,4}(?:\.[0-9]{1,4}){1,3}")


def elite_resource_version(value, category, minimum):
    """Return the exact release string or the normalized legacy numeric tuple for pairing."""
    if category == RELEASE_CATEGORY:
        try:
            parse_version(value)
        except ValueError as exc:
            raise ValueError(f"invalid elite project release version {value!r}") from exc
        return value
    # The original exporters wrote Gameplay. Retain compatibility with legacy
    # manifests that omit the category or leave it empty.
    if category not in (None, "", "Gameplay"):
        raise ValueError(f"unknown elite mod category {category!r}")
    if not isinstance(value, str) or not _LEGACY_VERSION.fullmatch(value):
        raise ValueError(f"invalid elite mod version {value!r}")
    parts = tuple(map(int, value.split(".")))
    normalized = parts + (0,) * (4 - len(parts))
    if normalized < minimum:
        raise ValueError(f"elite mod version {value!r} is older than {'.'.join(map(str, minimum))}")
    return normalized
