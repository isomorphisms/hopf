# Native compilation is independent of the Idriç fragment shader build.
# The shared ICK stage owns C compilation. The NDK assembles and links.
ABI ?= arm64-v8a
ifeq ($(filter $(ABI),armeabi-v7a arm64-v8a x86_64),)
$(error Select armeabi-v7a for the A1, arm64-v8a for the C67 or x86_64 for the emulator)
endif
FORTIFY_SOURCE ?= 2
include .ai-ci-ick/ick-android/Makefile
.DEFAULT_GOAL := apk
.DELETE_ON_ERROR:

OUT := $(CURDIR)/build/$(ABI)
GLUE := $(NDK)/sources/android/native_app_glue
LIB := $(OUT)/libhopf.so
APK := $(OUT)/Hopf-$(ABI).apk
PACKAGER := $(CURDIR)/.android-ndk/apk
HOPF_CFLAGS = $(ICK_EXTRA_FLAGS) $(ICK_NDK_FLAGS) -std=c17 -D_GNU_SOURCE \
    -D__ANDROID_API__=26 -D__ANDROID_MIN_SDK_VERSION__=26 -O2 -fPIC \
    -fstack-protector-strong -ffunction-sections -fdata-sections -isystem "$(GLUE)"

.PHONY: stage native apk
stage:
	test -x "$(ICK_COMPILER)" && test -x "$(NDK_CC)"
	test "$$("$(ICK_COMPILER)" -dumpmachine)" = "$(GNU_TARGET)"
	test "$(FORTIFY_SOURCE)" = 2
	grep -Fx 'source	$(ICK_REVISION)' "$(MATERIAL_POLICY)"
	grep -Fx 'abi	$(ABI)' "$(MATERIAL_POLICY)"
	grep -Fx 'fortify_source	2' "$(MATERIAL_POLICY)"
	test -f "$(GLUE)/android_native_app_glue.h"
	mkdir -p "$(OUT)"

# Recompile this small closure on each invocation, including included headers.
$(OUT)/app.s: app.c .rough/src/rotation.h FORCE | stage
	"$(ICK_COMPILER)" $(HOPF_CFLAGS) -I.rough/src \
	  -Wall -Wextra -Werror -S "$<" -o "$@"

$(OUT)/glue.s: $(GLUE)/android_native_app_glue.c FORCE | stage
	"$(ICK_COMPILER)" $(HOPF_CFLAGS) -S "$<" -o "$@"

$(OUT)/%.o: $(OUT)/%.s
	"$(NDK_CC)" $(TARGET_FLAGS) -fPIC -c "$<" -o "$@"

$(LIB): $(OUT)/app.o $(OUT)/glue.o
	"$(NDK_CC)" $(TARGET_FLAGS) -shared -Wl,--no-undefined,--gc-sections,-soname,libhopf.so \
	  -Wl,-z,max-page-size=16384,-z,common-page-size=16384 \
	  $^ -lGLESv3 -lEGL -landroid -llog -lm -o "$@.unstripped"
	"$(NDK_BIN)/llvm-strip" --strip-all -o "$@" "$@.unstripped"

native: $(LIB)
	"$(NDK_READELF)" -W -h -d -l --dyn-syms "$<" > "$(OUT)/native.txt"
	grep -E 'Class:[[:space:]]+$(ELF_CLASS)$$' "$(OUT)/native.txt"
	grep -E 'Machine:[[:space:]]+$(ELF_MACHINE)$$' "$(OUT)/native.txt"
	awk '$$1=="LOAD" {n++; if ($$NF!="0x4000") exit 1} END {if (!n) exit 1}' "$(OUT)/native.txt"
	awk '$$7!="UND" && $$8=="ANativeActivity_onCreate" {found=1} END {exit !found}' "$(OUT)/native.txt"
	grep -E 'NEEDED.*\[libGLESv3\.so\]' "$(OUT)/native.txt"
	grep -E 'NEEDED.*\[libEGL\.so\]' "$(OUT)/native.txt"

# Stable, public Wegert fixture for test builds only.
apk: native AndroidManifest.xml res/drawable/hopf.xml build/assets/hopf.frag
	test -s build/assets/hopf.frag
	test "$$(find build/assets -mindepth 1 -print)" = build/assets/hopf.frag
	ANDROID_PACKAGE_ID=org.isomorphisms.hopf.link ANDROID_EXPECTED_LABEL="Hopf Link" \
	  ANDROID_VERSION_CODE=2 ANDROID_VERSION_NAME=2-test \
	  ANDROID_MIN_SDK=26 ANDROID_TARGET_SDK=34 ANDROID_REQUIRE_NO_DEX=1 \
	  ANDROID_KEYSTORE="$(CURDIR)/signing/wegert/_/build/app/wegert-debug.keystore" \
	  ANDROID_KEYSTORE_TYPE=PKCS12 ANDROID_KEY_ALIAS=wegert-debug \
	  ANDROID_STORE_PASSWORD=wegert-debug ANDROID_KEY_PASSWORD=wegert-debug \
	  ANDROID_EXPECTED_CERT_SHA256=de9b1d47c5a65e6d46a204b79dd9ee566b9d3c9832ba81ebc4213d3392e92ff9 \
	  ANDROID_SOURCE_COMMIT="$$(git rev-parse --verify HEAD)" \
	  ANDROID_RES_DIR="$(CURDIR)/res" ANDROID_ASSET_DIR="$(CURDIR)/build/assets" \
	  SOURCE_DATE_EPOCH="$$(git log -1 --format=%ct)" ANDROID_EXPECTED_SOURCE_DATE_EPOCH="$$(git log -1 --format=%ct)" \
	  bash "$(PACKAGER)/build-nativeactivity-apk.sh" "$(CURDIR)/AndroidManifest.xml" "$(LIB)" "$(ABI)" "$(APK)"
	"$(ANDROID_GREASE)" "$(PACKAGER)/verify-nativeactivity-receipt.grease" "$(APK:.apk=.receipt.tsv)" "$(APK)"
	unzip -p "$(APK)" lib/$(ABI)/libhopf.so | cmp - "$(LIB)"
	unzip -p "$(APK)" assets/hopf.frag | cmp - build/assets/hopf.frag
	sha256sum "$(APK)"
