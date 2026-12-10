# Fold application SDK

Fold ABI 3 applications implement `pm_fold_app` from `include/pm_fold.h`. The host calls OPEN, KEY, PAINT and CLOSE on the UI thread. Draw on PAINT. Returning one from KEY exits. Keep callbacks bounded so that the firmware can service incoming input and panel refreshes. File paths start at the device volume root. The host passes the same manifest, logical path and services on desktop and Xtensa.

From the SDK root, build a tar for the intended platform. Activate ESP-IDF 5.5.4 for the device compiler.

```sh
python3 fold/build_app.py fold/examples/hello --target desktop --output hello-desktop.tar
python3 fold/build_app.py fold/examples/hello --target device --output hello-device.tar
```

Place the package in the Fold volume's apps directory and install it from App Loader. A package contains app.properties, the platform module and an optional 40 by 40 one-bit icon. Older PocketMage ELF packages use a different ABI.

## Chinese text

ABI 4 applications call `set_text_focus(context, 1)` when an editable field gains focus, and clear it on blur. Committed input arrives in `PM_FOLD_TEXT` as a borrowed UTF-8 span valid for that invocation. Keep the caret above the bottom 128 pixels while focused. Control and navigation keys continue through `PM_FOLD_KEY`. The host supplies ABI 3 to existing ABI 3 packages. The builder selects the ABI from app.properties. See `examples/chinese_note` and `examples/hello` for both versions.

The same 24px font is embedded by the device and desktop builds. To reproduce it, download the inputs listed in `assets/sources.json` under their listed filenames and run `python3 fold/tools/generate_font.py INPUT_DIR` from the SDK root with the recorded rasterizer versions. The individual font licenses and the character inventory's upstream license are distributed in assets.
