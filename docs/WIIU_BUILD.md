# Native Wii U build and local WUP packaging

This branch builds a native PowerPC RPX for Wii U with devkitPro WUT, the GX2/WHB libraries and the static CafeGLSL portlib. The game data is always prepared from the user's own WiiWare WAD; it is not stored in this repository.

## Build the RPX

The checked-in Dockerfile uses the same devkitPPC base used by the CafeGLSL release and copies its `libcafeglsl.a` portlib into the image:

```sh
docker build --pull -f tools/Dockerfile.wiiu -t castlevania-rebirth-wiiu-builder .
docker run --rm -v "$PWD:/workspace" -w /workspace \
  castlevania-rebirth-wiiu-builder \
  make -C src -f Makefile.wiiu
```

The expected output is `src/CastlevaniaReBirth.rpx`. The current GX2 renderer is experimental: packed/intensity/depth EFB copies, full GamePad (DRC) mirroring, edge-case TEV behavior and hardware testing remain outstanding. The RPX is an intermediate build product; the requested user deliverable is the `.wup` archive created in the next step. A successful RPX build alone does not mean the game has been play-tested.

## Prepare game data

Install the Python dependency and extract a WAD that you legally own:

```sh
python3 -m pip install libWiiPy
python3 tools/prepare_wad.py /path/to/your/Castlevania_ReBirth_NTSC-U.wad game
```

The output `game/` folder contains the decrypted content and metadata used by the runtime. Keep it local; do not commit it or upload it with the source repository.

## Package an installable title

The packaging script invokes a separately obtained NUSPacker JAR. CafeGLSL is already statically linked into the RPX, so no `glslcompiler.rpl` is needed.

Set `WIIU_COMMON_KEY` in the local shell and provide a new homebrew title ID and metadata values assigned for your own installation. Do not reuse the original WiiWare title ID:

```sh
export WIIU_COMMON_KEY=YOUR_32_HEX_CHARACTER_WII_U_COMMON_KEY
python3 tools/package_wup.py \
  --rpx src/CastlevaniaReBirth.rpx \
  --game-dir game \
  --nuspacker-jar /path/to/NUSPacker.jar \
  --title-id 00050000XXXXXXXX \
  --product-code YOUR_UNIQUE_PRODUCT_CODE \
  --group-id XXXXXXXX \
  --company-code YOUR_CODE \
  --output dist/CastlevaniaReBirth-WiiU.wup
```

The `.wup` produced by this script is a ZIP container of the NUSPacker output files, plus an install note. Extract its contents to `sd:/install/CastlevaniaReBirth/` and use a homebrew WUP installer in an environment that supports unsigned homebrew titles. The common key, title ID, product code, group ID, company code and NUSPacker JAR are deliberately not included in this repository.

## Validation still required

The repository CI checks cross-compilation and uploads the RPX artifact. Final acceptance still requires installing the locally packaged title in Cemu or on a Wii U and checking boot, audio, input, TV output, DRC output, EFB copy formats, save persistence and exit/suspend behavior. Do not treat a CI RPX build as a substitute for those tests.
