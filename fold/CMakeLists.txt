add_library(pocketmage_fold_sdk STATIC src/display.cpp src/input.cpp src/store.cpp)
target_compile_features(pocketmage_fold_sdk PUBLIC cxx_std_17)
target_include_directories(pocketmage_fold_sdk PUBLIC include PRIVATE third_party/font)
