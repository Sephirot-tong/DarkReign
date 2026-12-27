"""Make a local Finder app beside the existing macOS runtime and saves."""

from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import tempfile


def package(engine: Path, version: str):
    root = engine.parent
    if not (root / "gamedata/dkreign.exe").is_file():
        raise SystemExit(f"Import the GOG data into {root / 'gamedata'} first.")
    name = "Dark Reign"
    identifier = "org.darkreignre.game"
    app = root / f"{name}.app"
    if app.exists():
        info = app / "Contents/Info.plist"
        if app.is_symlink() or not info.is_file() or plistlib.loads(info.read_bytes()).get("CFBundleIdentifier") != identifier:
            raise SystemExit(f"Refusing to replace an unrelated app at {app}")
    with tempfile.TemporaryDirectory(dir=root) as tmp:
        fresh = Path(tmp) / app.name
        contents = fresh / "Contents"
        binary = contents / "MacOS" / name
        binary.parent.mkdir(parents=True)
        shutil.copy(engine, binary)
        resources = contents / "Resources"
        resources.mkdir()
        metadata = {
            "CFBundleName": name,
            "CFBundleDisplayName": name,
            "CFBundleExecutable": binary.name,
            "CFBundleIdentifier": identifier,
            "CFBundlePackageType": "APPL",
            "CFBundleInfoDictionaryVersion": "6.0",
            "CFBundleShortVersionString": version,
            "CFBundleVersion": version,
            "LSApplicationCategoryType": "public.app-category.strategy-games",
            "NSHighResolutionCapable": True,
            # SDL_GetBasePath should locate gamedata, conf and save beside the app.
            "SDL_FILESYSTEM_BASE_DIR_TYPE": "parent",
        }
        icon = Path(__file__).resolve().parents[1] / "gog/app/goggame-1207658904.ico"
        if icon.is_file():
            target = resources / "DarkReign.icns"
            subprocess.run(["sips", "-s", "format", "icns", icon, "--out", target], check=True)
            metadata["CFBundleIconFile"] = target.name
        (contents / "Info.plist").write_bytes(plistlib.dumps(metadata))
        subprocess.run(["codesign", "--force", "--sign", "-", fresh], check=True)
        subprocess.run(["codesign", "--verify", "--strict", fresh], check=True)
        previous = Path(tmp) / "previous.app"
        if app.exists():
            app.rename(previous)
        try:
            fresh.rename(app)
        except OSError:
            if previous.exists():
                previous.rename(app)
            raise
    print(app)


if __name__ == "__main__":
    package(Path(sys.argv[1]).absolute(), sys.argv[2])
