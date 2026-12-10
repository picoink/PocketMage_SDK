# Fold application SDK

Fold ABI 3 applications implement `pm_fold_app` from `include/pm_fold.h`. The host calls OPEN, KEY, PAINT and CLOSE on the UI thread. Draw on PAINT. Returning one from KEY exits. Keep callbacks bounded so that the firmware can service incoming input and panel refreshes. File paths start at the device volume root. The host passes the same manifest, logical path and services on desktop and Xtensa.

From the SDK root, build a tar for the intended platform. Activate ESP-IDF 5.5.4 for the device compiler.

```sh
python3 fold/build_app.py fold/examples/hello --target desktop --output hello-desktop.tar
python3 fold/build_app.py fold/examples/hello --target device --output hello-device.tar
```

Place the package in the Fold volume's apps directory and install it from App Loader. A package contains app.properties, the platform module and an optional 40 by 40 one-bit icon. Older PocketMage ELF packages use a different ABI.
