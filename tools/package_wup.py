#!/usr/bin/env python3
"""Build a user-owned Wii U WUP package from the native RPX and a prepared game dump.

The output .wup is a ZIP container of the normal WUP Installer files emitted by
NUSPacker. Extract it under sd:/install/<title-name>/ before using WUP Installer.
No keys, game dump, Nintendo SDK, or NUSPacker binary is stored in this repo.
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path
from xml.sax.saxutils import escape


LOCALES = ("ja", "en", "fr", "de", "it", "es", "zhs", "ko", "nl", "pt", "ru", "zht")


def write_tga(path: Path, width: int, height: int, kind: str) -> None:
    """Write a small original 24-bit TGA placeholder (no copyrighted game artwork)."""
    path.parent.mkdir(parents=True, exist_ok=True)
    header = bytearray(18)
    header[2] = 2
    header[12:14] = width.to_bytes(2, "little")
    header[14:16] = height.to_bytes(2, "little")
    header[16] = 24
    header[17] = 0x20
    with path.open("wb") as out:
        out.write(header)
        for y in range(height):
            for x in range(width):
                edge = min(x, y, width - 1 - x, height - 1 - y)
                if kind == "icon":
                    # Original midnight-blue tile with a red diagonal stripe.
                    red = 150 if abs(x - y) < max(4, width // 18) else 25
                    green = 28 if red > 100 else 18
                    blue = 38 if red > 100 else 58
                else:
                    # Neutral slate gradient with a narrow crimson band.
                    band = abs(x - width // 2) < max(3, width // 60)
                    red = 116 if band else 18 + (y * 14 // max(1, height))
                    green = 20 if band else 24 + (y * 18 // max(1, height))
                    blue = 34 if band else 45 + (y * 22 // max(1, height))
                    if edge < max(2, height // 90):
                        red, green, blue = 55, 30, 42
                out.write(bytes((blue & 255, green & 255, red & 255)))


def app_xml(title_id: str, group_id: str, os_version: str, sdk_version: int) -> str:
    return f"""<?xml version="1.0" encoding="utf-8"?>
<app type="complex" access="777">
  <version type="unsignedInt" length="4">1</version>
  <os_version type="hexBinary" length="8">{os_version}</os_version>
  <title_id type="hexBinary" length="8">{title_id}</title_id>
  <title_version type="hexBinary" length="2">0000</title_version>
  <sdk_version type="unsignedInt" length="4">{sdk_version}</sdk_version>
  <app_type type="hexBinary" length="4">80000000</app_type>
  <group_id type="hexBinary" length="4">{group_id}</group_id>
  <os_mask type="hexBinary" length="32">0000000000000000000000000000000000000000000000000000000000000000</os_mask>
</app>
"""


def meta_xml(title_id: str, group_id: str, product_code: str,
             company_code: str, title: str, publisher: str, os_version: str) -> str:
    lines = [
        '<?xml version="1.0" encoding="utf-8"?>',
        '<menu type="complex" access="777">',
        '  <version type="unsignedInt" length="4">1</version>',
        f'  <product_code type="string" length="32">{escape(product_code)}</product_code>',
        '  <content_platform type="string" length="32">WUP</content_platform>',
        f'  <company_code type="string" length="8">{escape(company_code)}</company_code>',
        '  <mastering_date type="string" length="32"></mastering_date>',
        '  <logo_type type="unsignedInt" length="4">0</logo_type>',
        '  <app_launch_type type="hexBinary" length="4">00000000</app_launch_type>',
        '  <invisible_flag type="hexBinary" length="4">00000000</invisible_flag>',
        '  <no_managed_flag type="hexBinary" length="4">00000000</no_managed_flag>',
        '  <no_event_log type="hexBinary" length="4">00000000</no_event_log>',
        '  <no_icon_database type="hexBinary" length="4">00000000</no_icon_database>',
        '  <launching_flag type="hexBinary" length="4">00000004</launching_flag>',
        '  <install_flag type="hexBinary" length="4">00000000</install_flag>',
        '  <closing_msg type="unsignedInt" length="4">1</closing_msg>',
        '  <title_version type="unsignedInt" length="4">0</title_version>',
        f'  <title_id type="hexBinary" length="8">{title_id}</title_id>',
        f'  <group_id type="hexBinary" length="4">{group_id}</group_id>',
        '  <boss_id type="hexBinary" length="8">0000000000000000</boss_id>',
        f'  <os_version type="hexBinary" length="8">{os_version}</os_version>',
        '  <app_size type="hexBinary" length="8">0000000000000000</app_size>',
        '  <common_save_size type="hexBinary" length="8">0000000000100000</common_save_size>',
        '  <account_save_size type="hexBinary" length="8">0000000000000000</account_save_size>',
        '  <common_boss_size type="hexBinary" length="8">0000000000000000</common_boss_size>',
        '  <account_boss_size type="hexBinary" length="8">0000000000000000</account_boss_size>',
        '  <save_no_rollback type="unsignedInt" length="4">0</save_no_rollback>',
        '  <join_game_id type="hexBinary" length="4">00000000</join_game_id>',
        '  <join_game_mode_mask type="hexBinary" length="8">0000000000000000</join_game_mode_mask>',
        '  <bg_daemon_enable type="unsignedInt" length="4">1</bg_daemon_enable>',
        '  <olv_accesskey type="unsignedInt" length="4">0</olv_accesskey>',
        '  <wood_tin type="unsignedInt" length="4">0</wood_tin>',
        '  <e_manual type="unsignedInt" length="4">0</e_manual>',
        '  <e_manual_version type="unsignedInt" length="4">0</e_manual_version>',
        '  <region type="hexBinary" length="4">FFFFFFFF</region>',
        '  <drc_use type="unsignedInt" length="4">1</drc_use>',
        '  <network_use type="unsignedInt" length="4">0</network_use>',
        '  <online_account_use type="unsignedInt" length="4">0</online_account_use>',
        '  <direct_boot type="unsignedInt" length="4">0</direct_boot>',
    ]
    for locale in LOCALES:
        lines.append(f'  <longname_{locale} type="string" length="512">{escape(title)}</longname_{locale}>')
    for locale in LOCALES:
        lines.append(f'  <shortname_{locale} type="string" length="256">{escape(title)}</shortname_{locale}>')
    for locale in LOCALES:
        lines.append(f'  <publisher_{locale} type="string" length="256">{escape(publisher)}</publisher_{locale}>')
    lines.extend([
        '  <ext_dev_nunchaku type="unsignedInt" length="4">0</ext_dev_nunchaku>',
        '  <ext_dev_classic type="unsignedInt" length="4">0</ext_dev_classic>',
        '  <ext_dev_urcc type="unsignedInt" length="4">1</ext_dev_urcc>',
        '  <eula_version type="unsignedInt" length="4">0</eula_version>',
        '  <reserved_flag0 type="hexBinary" length="4">00010001</reserved_flag0>',
        '  <reserved_flag1 type="hexBinary" length="4">00000000</reserved_flag1>',
        '  <reserved_flag2 type="hexBinary" length="4">00000000</reserved_flag2>',
        '  <reserved_flag3 type="hexBinary" length="4">00000000</reserved_flag3>',
        '  <reserved_flag4 type="hexBinary" length="4">00000000</reserved_flag4>',
        '  <reserved_flag5 type="hexBinary" length="4">00000000</reserved_flag5>',
        '  <reserved_flag6 type="hexBinary" length="4">00000003</reserved_flag6>',
        '  <reserved_flag7 type="hexBinary" length="4">00000000</reserved_flag7>',
        '</menu>',
        '',
    ])
    return "\n".join(lines)


def validate_game_dir(game_dir: Path) -> None:
    required = ("main.dol", "tmd.bin", "ticket.bin", "content")
    missing = [name for name in required if not (game_dir / name).exists()]
    if missing:
        raise SystemExit("Prepared game directory is missing: " + ", ".join(missing))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rpx", type=Path, required=True)
    parser.add_argument("--game-dir", type=Path, required=True,
                        help="Output of tools/prepare_wad.py for the user's own WAD")
    parser.add_argument("--output", type=Path, default=Path("dist/CastlevaniaReBirth-WiiU.wup"))
    parser.add_argument("--title-id", required=True,
                        help="New homebrew title ID in 00050000XXXXXXXX form; never the original WiiWare ID")
    parser.add_argument("--product-code", required=True, help="Unique WUP product code (max 32 chars)")
    parser.add_argument("--group-id", required=True, help="8 hexadecimal digits")
    parser.add_argument("--company-code", required=True, help="Company code, up to 8 characters")
    parser.add_argument("--publisher", default="Community Port")
    parser.add_argument("--title", default="Castlevania ReBirth")
    parser.add_argument("--os-version", default="000500101000400A")
    parser.add_argument("--sdk-version", type=int, default=20811)
    parser.add_argument("--nuspacker-jar", type=Path,
                        default=Path(os.environ.get("NUSPACKER_JAR", "NUSPacker.jar")))
    parser.add_argument("--common-key", default=os.environ.get("WIIU_COMMON_KEY"),
                        help="Wii U common key; prefer WIIU_COMMON_KEY environment variable")
    args = parser.parse_args()

    title_id = args.title_id.upper()
    group_id = args.group_id.upper()
    os_version = args.os_version.upper()
    if not re.fullmatch(r"00050000[0-9A-F]{8}", title_id):
        parser.error("--title-id must be 16 hex digits beginning 00050000")
    if not re.fullmatch(r"[0-9A-F]{8}", group_id):
        parser.error("--group-id must be exactly 8 hexadecimal digits")
    if not re.fullmatch(r"[0-9A-F]{16}", os_version):
        parser.error("--os-version must be exactly 16 hexadecimal digits")
    if not args.product_code or len(args.product_code) > 32:
        parser.error("--product-code must contain 1-32 characters")
    if not args.company_code or len(args.company_code) > 8:
        parser.error("--company-code must contain 1-8 characters")
    if args.output.suffix.lower() != ".wup":
        parser.error("--output must use the .wup extension")
    if not args.common_key or not re.fullmatch(r"[0-9A-Fa-f]{32}", args.common_key):
        parser.error("Provide the 32-character WIIU_COMMON_KEY environment variable or --common-key")
    if not args.rpx.is_file():
        parser.error(f"RPX not found: {args.rpx}")
    if not args.nuspacker_jar.is_file():
        parser.error(f"NUSPacker JAR not found: {args.nuspacker_jar}")
    validate_game_dir(args.game_dir)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="castlevania-wup-") as tmp:
        tmpdir = Path(tmp)
        stage = tmpdir / "input"
        (stage / "code").mkdir(parents=True)
        (stage / "content").mkdir()
        (stage / "meta").mkdir()
        shutil.copy2(args.rpx, stage / "code" / "CastlevaniaReBirth.rpx")
        shutil.copytree(args.game_dir, stage / "content" / "game", dirs_exist_ok=True)
        (stage / "code" / "app.xml").write_text(
            app_xml(title_id, group_id, os_version, args.sdk_version), encoding="utf-8")
        (stage / "meta" / "meta.xml").write_text(
            meta_xml(title_id, group_id, args.product_code, args.company_code,
                     args.title, args.publisher, os_version), encoding="utf-8")
        write_tga(stage / "meta" / "iconTex.tga", 128, 128, "icon")
        write_tga(stage / "meta" / "bootTvTex.tga", 1280, 720, "splash")
        write_tga(stage / "meta" / "bootDrcTex.tga", 854, 480, "splash")

        packed = tmpdir / "packed"
        command = [
            "java", "-jar", str(args.nuspacker_jar.resolve()),
            "-in", str(stage), "-out", str(packed),
            "-tID", title_id, "-encryptKeyWith", args.common_key,
        ]
        print("Packing WUP with NUSPacker...")
        subprocess.run(command, check=True)

        payload_files = sorted(p for p in packed.rglob("*") if p.is_file())
        if not payload_files:
            raise SystemExit("NUSPacker returned successfully but produced no package files.")
        payload_names = {p.name.lower() for p in payload_files}
        missing_metadata = {"title.tmd", "title.tik", "title.cert"} - payload_names
        if missing_metadata:
            raise SystemExit(
                "NUSPacker output is missing required WUP metadata: " +
                ", ".join(sorted(missing_metadata))
            )
        if not any(p.suffix.lower() == ".app" for p in payload_files):
            raise SystemExit("NUSPacker output contains no .app content files; refusing to create an invalid WUP archive.")

        readme = (
            "Castlevania ReBirth Wii U install package\n"
            f"Title ID: {title_id}\n\n"
            "This .wup file is a ZIP container holding the WUP Installer output files.\n"
            "Extract all files to sd:/install/CastlevaniaReBirth/ and install with WUP Installer GX2\n"
            "under a homebrew environment that supports unsigned homebrew titles.\n"
            "The original WiiWare WAD/game data is supplied by the end user and is not included\n"
            "in this repository. Do not install to a stock/unpatched system menu.\n"
        )
        # Write beside the destination, validate the ZIP, then atomically replace
        # the previous package so an interrupted run cannot leave a partial .wup.
        fd, temporary_name = tempfile.mkstemp(
            prefix=args.output.name + ".", suffix=".tmp", dir=args.output.parent
        )
        os.close(fd)
        temporary_output = Path(temporary_name)
        try:
            with zipfile.ZipFile(temporary_output, "w", compression=zipfile.ZIP_STORED) as archive:
                archive.writestr("INSTALL.txt", readme)
                for path in payload_files:
                    archive.write(path, path.relative_to(packed).as_posix())
            with zipfile.ZipFile(temporary_output, "r") as archive:
                corrupt_member = archive.testzip()
                if corrupt_member is not None:
                    raise SystemExit(f"Generated WUP ZIP failed CRC validation at {corrupt_member}")
            os.replace(temporary_output, args.output)
        finally:
            temporary_output.unlink(missing_ok=True)
    print(f"Created {args.output} ({args.output.stat().st_size} bytes)")
    print("Extract the archive into sd:/install/CastlevaniaReBirth/ before using WUP Installer GX2.")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except subprocess.CalledProcessError as exc:
        print(f"WUP packaging failed: {exc}", file=sys.stderr)
        raise SystemExit(exc.returncode or 1)
