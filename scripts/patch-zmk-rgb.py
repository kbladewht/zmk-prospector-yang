"""Temporary ZMK rgb_underglow patch that adds the 23 QMK matrix effects."""
from pathlib import Path
import shutil
import sys


def replace(path, old, new, marker):
    text = path.read_text()
    if marker in text:
        return
    if text.count(old) != 1:
        raise ValueError(f"Unexpected ZMK anchor: {path}: {old}")
    path.write_text(text.replace(old, new, 1))


def apply(app):
    app = Path(app)
    repo = Path(__file__).resolve().parent.parent
    target = app / "src/corne_rgb"
    shutil.copytree(repo / "src/rgb-effects", target, dirs_exist_ok=True)

    rgb = app / "src/rgb_underglow.c"
    backup = app / "src/rgb_underglow.c.corne_l_orig"
    if not backup.exists():
        shutil.copy2(rgb, backup)

    replace(rgb, "enum rgb_underglow_effect {",
            '#include "corne_rgb/count.h"\nenum rgb_underglow_effect {',
            "corne_rgb/count.h")
    replace(rgb, "    UNDERGLOW_EFFECT_NUMBER //",
            "    UNDERGLOW_EFFECT_NUMBER = 4 + CORNE_MATRIX_EFFECTS //",
            "4 + CORNE_MATRIX_EFFECTS")
    replace(rgb, "static void zmk_rgb_underglow_tick(struct k_work *work) {",
            '#include "corne_rgb/matrix.h"\nstatic void zmk_rgb_underglow_tick(struct k_work *work) {',
            "corne_rgb/matrix.h")
    replace(rgb, "    switch (state.current_effect) {",
            "    switch (state.current_effect) {\n"
            "    default: corne_matrix_tick(state.current_effect - 4); break;",
            "corne_matrix_tick(")


def restore(app):
    app = Path(app)
    rgb = app / "src/rgb_underglow.c"
    backup = app / "src/rgb_underglow.c.corne_l_orig"
    if backup.exists():
        shutil.copy2(backup, rgb)
        backup.unlink()
    shutil.rmtree(app / "src/corne_rgb", ignore_errors=True)


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in ("apply", "restore"):
        raise SystemExit(f"Usage: {sys.argv[0]} apply|restore <zmk-app>")
    globals()[sys.argv[1]](sys.argv[2])
