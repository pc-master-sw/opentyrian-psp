"""Prepare the pinned OpenTyrian2000 sources for the shared PSP backend."""
import sys
from pathlib import Path


def replace_once(source, old, new):
    text = source.read_text(encoding="utf-8")
    if text.count(old) != 1:
        raise ValueError(f"{source}: unexpected upstream source")
    source.write_text(text.replace(old, new), encoding="utf-8")


root = Path(sys.argv[1]) / "src"
replace_once(
    root / "sprite.c",
    "\tfree_sprite2s(&spriteSheet12);\n}",
    "\tfree_sprite2s(&spriteSheet12);\n\tfree_sprite2s(&spriteSheetT2000);\n}",
)
replace_once(
    root / "video_scale.c",
    "void set_scaler_by_name(const char *name)\n{",
    "void set_scaler_by_name(const char *name)\n{\n"
    "\t// The PSP GE scales the original 320x200 frame directly.\n"
    "\tname = \"None\";",
)
replace_once(
    root / "config.c",
    "const char *get_user_directory(void)\n{",
    "const char *get_user_directory(void)\n{\n"
    "#ifdef TARGET_PSP\n"
    "\t// The entry point sets cwd to the EBOOT directory.\n"
    "\treturn \".\";\n"
    "#endif",
)
replace_once(
    root / "game_menu.c",
    "\tchar tempStr[67];",
    "\tchar tempStr[sizeof(mainMenuHelp[0])];",
)
for deadline in ("target", "target2"):
    replace_once(
        root / "nortsong.c",
        f"\t{deadline} = SDL_GetTicks() + delay * delayPeriod;",
        "\t// Convert the duration before adding it to the absolute tick count.\n"
        f"\t{deadline} = SDL_GetTicks() + (Uint32)(delay * delayPeriod);",
    )
replace_once(
    root / "video.h",
    "\tSCALE_CENTER,\n\tSCALE_INTEGER,\n\tSCALE_ASPECT_8_5,\n\tSCALE_ASPECT_4_3,",
    "\tSCALE_ASPECT_4_3,\n\tSCALE_STRETCH,",
)
replace_once(
    root / "config.h",
    "void JE_saveConfiguration(void);",
    "void JE_saveConfiguration(void);\nbool save_opentyrian_config(void);",
)
setup = root / "opentyr.c"
replace_once(setup, "static size_t getDisplayPickerItemsCount(void)",
             "#ifndef TARGET_PSP\nstatic size_t getDisplayPickerItemsCount(void)")
replace_once(setup, "static size_t getScalingModePickerItemsCount(void)",
             "#endif\n\nstatic size_t getScalingModePickerItemsCount(void)")
replace_once(
    setup,
    '\t\t\t\t{ MENU_ITEM_DISPLAY, "Display:", "Change the display mode.", getDisplayPickerItemsCount, getDisplayPickerItem },\n'
    '\t\t\t\t{ MENU_ITEM_SCALER, "Scaler:", "Change the pixel art scaling algorithm.", getScalerPickerItemsCount, getScalerPickerItem },\n',
    "",
)
replace_once(
    setup,
    '"Scaling Mode:", "Change the scaling mode."',
    '"Scaling Mode:", "Choose 4:3 or stretch to fill the PSP screen."',
)
replace_once(
    setup,
    "\t\t\t\t\tscaling_mode = pickerSelectedIndex;",
    "\t\t\t\t\tif (scaling_mode != pickerSelectedIndex)\n"
    "\t\t\t\t\t{\n"
    "\t\t\t\t\t\tscaling_mode = pickerSelectedIndex;\n"
    "\t\t\t\t\t\tsave_opentyrian_config();\n"
    "\t\t\t\t\t}",
)
replace_once(
    root / "keyboard.c",
    "#ifdef WITH_SDL3\nbool windowHasFocus = true;",
    "// The native PSP backend does not create an SDL window.\n"
    "#if defined(WITH_SDL3) || defined(TARGET_PSP)\nbool windowHasFocus = true;",
)
replace_once(root / "keyboard.c", "                mxrel = 0;\n                myrel = 0;\n", "")
replace_once(
    root / "keyboard.c",
    "\t\t\tcase SDL_MOUSEBUTTONUP:\n"
    "                bx = (Sint32)ev.button.x;\n"
    "                by = (Sint32)ev.button.y;\n\n"
    "                mapWindowPointToScreen((Sint32 *)&bx, (Sint32 *)&by);",
    "\t\t\tcase SDL_MOUSEBUTTONUP:",
)
