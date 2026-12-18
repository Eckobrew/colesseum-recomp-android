#!/usr/bin/env python3
"""Select the Android adaptive launcher icon style (standard by default, or pix)."""
import argparse
import os
from pathlib import Path
import shutil

VALID_STYLES = ("standard", "pix")


def resolve_style(cli_style: str | None, root: Path) -> str:
    if cli_style:
        style = cli_style.strip().lower()
    elif os.environ.get("COLOSSEUM_ICON_STYLE"):
        style = os.environ["COLOSSEUM_ICON_STYLE"].strip().lower()
    else:
        pref = root / "local_assets/branding/icon-style.txt"
        style = pref.read_text(encoding="utf-8").strip().lower() if pref.is_file() else "standard"
    if style not in VALID_STYLES:
        raise SystemExit(f"Unknown icon style {style!r}; expected one of: {', '.join(VALID_STYLES)}")
    return style


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--icon-style", default=None, help="Icon style: standard (default) or pix")
    args = parser.parse_args()

    root = Path(__file__).resolve().parents[1]
    style = resolve_style(args.icon_style, root)
    src_dir = root / "android/app/src/main/res/drawable"
    out = root / "android/app/build/generated/branding/drawable"
    out.mkdir(parents=True, exist_ok=True)

    for stale in ("personal_colosseum_logo.png", "ic_launcher_art.xml", "ic_launcher_bg_active.xml", "ic_launcher_fg_active.xml"):
        (out / stale).unlink(missing_ok=True)

    shutil.copyfile(src_dir / f"ic_launcher_background_{style}.xml", out / "ic_launcher_bg_active.xml")
    shutil.copyfile(src_dir / f"ic_launcher_foreground_{style}.xml", out / "ic_launcher_fg_active.xml")
    print(f"Android launcher icon staged: {style} (with Material You monochrome layer).")


if __name__ == "__main__":
    main()
