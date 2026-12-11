# Fold application SDK

Fold applications implement `pm_fold_app` from `include/pm_fold.h`. The host calls OPEN, KEY, PAINT and CLOSE on the UI thread. Draw on PAINT. Returning one from KEY exits. Keep callbacks bounded so that the firmware can service incoming input and panel refreshes. File paths start at the device volume root. The host passes the same manifest, logical path and services on desktop and Xtensa.

From the SDK root, build a tar for the intended platform. Activate ESP-IDF 5.5.4 for the device compiler.

```sh
python3 fold/build_app.py fold/examples/hello --target desktop --output hello-desktop.tar
python3 fold/build_app.py fold/examples/hello --target device --output hello-device.tar
```

Place the package in the Fold volume's apps directory and install it from App Loader. A package contains app.properties, the platform module and an optional 40 by 40 one-bit icon. Older PocketMage ELF packages use a different ABI.

## Chinese text

ABI 5 applications call `set_text_focus(context, 1)` when an editable field gains focus, and clear it on blur. Committed input arrives in `PM_FOLD_TEXT` as a borrowed UTF-8 span valid for that invocation. Keep the caret above the bottom 144 pixels while focused. Control and navigation keys continue through `PM_FOLD_KEY`. Declare `abi=5` in app.properties. Use `measure` to wrap UTF-8 text into the available width. Both bundled examples use this contract.

Firmware and desktop builds share the 24 px interface font and the compressed 72 px Noto/Plangothic writing atlas. The renderer area-samples the larger atlas for 48 px text and draws it at native resolution for 72 px text. To reproduce it, download the inputs listed in `assets/sources.json` under their listed filenames and run `python3 fold/tools/generate_font.py INPUT_DIR` from the SDK root with the recorded rasterizer versions. Run `python3 fold/tools/generate_large_font.py INPUT_DIR` to reproduce the writing atlas. Run `python3 fold/tools/generate_small_font.py INPUT_DIR` for the 24 px Latin and 32 px interface glyphs. Small outlines are rasterized at 4× the target size with a quarter-pixel of added stroke, area-filtered, then quantized for the monochrome panel. The 32 px set includes interface labels, printable ASCII and frequent single characters. Other characters at 32 px use the writing atlas. The individual font licenses and the character inventory's upstream license are distributed in assets.
