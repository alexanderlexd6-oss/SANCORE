#!/usr/bin/env python3
"""Downloads what deps/ is made from into deps/<folder>/ (gitignored) and checks each file against its sha256.

usage: fetch-deps.py

The same on Windows, Linux and macOS: only Python's standard library, no curl or sha256sum. tools/fetch-deps.sh runs
this. A file already there is checked and not fetched again; a download that's cut off goes on from where it stopped
(<file>.part) the next time. tools/extract-deps.sh unpacks what it fetched (README.md, "Getting started").

No game file is fetched: the build doesn't need one (README.md, "Game files").
"""
import hashlib
import os
import shutil
import sys
import time
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# (folder of deps/, file, url, sha256): each from its original publisher, or an archive of it, where one exists
FILES = [
    ("vsnet2002", "en_vs.net_pro_full.exe", "https://archive.org/download/en_vs.net_pro_full/en_vs.net_pro_full.exe",
     "440949f3d152ee0375050c2961fc3c94786780b5aae7f6a861a5837e03bf2dac"),
    ("dx90bsdk", "dx90bsdk.exe", "https://archive.org/download/dx90bsdk/dx90bsdk.exe",
     "8949747e609c4d8422772ad4334d86199e69411e1fbd2ae043cf8783e8f2c31b"),
    ("qt6sdk", "QT6SDK_Win.zip",
     "https://ftpmirror.your.org/pub/misc/apple/ftp.apple.com/developer/Development_Kits/QT6SDK_Win.zip",
     "b5a921394d642c7b3228ac755ffb63d8497751beed24286af8387aae4fda67ff"),
    ("rw36", "RW36.zip", "http://aap.papnet.eu/RW/RW36.zip",
     "fad9555d05e4aa4e97ca51a0ce077563868b6c837ee1a387a6626e65c85ee64c"),
    # RenderWare's compiler, VC6 SP5 with the Processor Pack: the Visual C++ 6.0 disc only for MSPDB60.DLL, SP5 for
    # the compiler and the Processor Pack for its C2.DLL
    ("vc6", "VCP600ENU1.7z", "https://archive.org/download/X04-58170/1999-02_X04-58170_X04-58170_VCP600ENU1.7z",
     "4e3fa95110e263fe4a42fe151b3f5208d414db72c006beee999a76c6c0ed4261"),
    ("vc6", "vs6sp5.exe", "https://archive.org/download/vcpp5/vs6sp5.exe",
     "10a834041223ad21181c0e87c0a90930d976498556af2e8f959a044101e6a604"),
    ("vc6", "vcpp5.exe", "https://archive.org/download/vcpp5/vcpp5.exe",
     "96817df1bb0cb58e5b1d0fbcc5b993a63548182add1fbff66365401203ecfb6c"),
    # the Windows Media Format 9 Series SDK, for wmsdkidl.h's GUIDs and wmsdk.h's strings (the game's osw/video code
    # includes them with initguid.h): Microsoft's own download, kept by the Wayback Machine
    ("wmfsdk9", "WMFormatSDK.exe", "https://web.archive.org/web/20060106061547id_/http://download.microsoft.com/download/"
     "0/9/6/096c0a87-9edc-40a5-9ebc-ee8e3605ddb2/WMFormatSDK.exe",
     "50b703ab27f03fc9e909f3ff9707cf6a81d7054bb0a761324b4b5df0b97131d5"),
    # the Ogg Vorbis SDK of Nov 2003 (vorbisfile.h and vorbisfile.lib), vorbis.com's own download, kept by the Wayback
    # Machine
    ("oggvorbis-win32sdk-1.0.1", "OggVorbis-win32sdk-1.0.1.zip",
     "https://web.archive.org/web/20160420051043id_/http://www.vorbis.com/files/1.0.1/windows/OggVorbis-win32sdk-1.0.1.zip",
     "fead50bbdf6a17e695b8b628f4ebe2c64a8f589ca6b983909484f4f361afbfcc"),
    # Creative's EAX 4.0 eax.h (rev 1.6.3, Feb 2003), as Jedi Academy's released source has it: Creative's SDK isn't
    # online
    ("eax40/include", "eax.h", "https://raw.githubusercontent.com/grayj/Jedi-Academy/master/codemp/client/eax/eax.h",
     "10b2b2c4532185009280e64200c892e470dfe59fba2be3d74a6074709eb55b97"),
    # Creative's EAX Unified import library (EAX.DLL by ordinal, EAXDirectSoundCreate8 at 6), as the EAX 2.0 SDK in
    # Dark Basic Pro's released source has it: Creative's EAX 4.0 Unified SDK download is login-only and not archived
    ("eax-unified/lib", "eax.lib",
     "https://raw.githubusercontent.com/Dark-Basic-Software-Limited/Dark-Basic-Pro/Initial-Files/SDK/EAX2/Libs/eax.lib",
     "0c18782e18790cef8ff1b74226248211ab9eba95744b56e30eb0d54ad1522fa8"),
    # the IDE projects' Normal x64 only (#4835): Microsoft's D3DX9 package from nuget.org (the June 2010 DirectX SDK's
    # D3DX, its x64 d3dx9.lib and d3dx9_43.dll), signed by Microsoft; DirectX 9.0b's d3dx9.lib is 32-bit only
    ("dxsdk-d3dx", "microsoft.dxsdk.d3dx.9.29.952.8.nupkg",
     "https://api.nuget.org/v3-flatcontainer/microsoft.dxsdk.d3dx/9.29.952.8/microsoft.dxsdk.d3dx.9.29.952.8.nupkg",
     "ead0906ae8a26c18a7525da7490127a2110f7c58f18293738283e30e97c6ea4b"),
    # the IDE projects' Normal (Win32 and x64, vs2025, #4835): OpenAL Soft 1.25.2's Windows binaries from openal-soft.org
    # (LGPL-2.1-or-later; the same file as the GitHub release's, whose sha256 GitHub lists), for the Linux port's
    # DirectSound on OpenAL with EFX's reverb in place of Creative's EAX.DLL: its headers, import libraries and
    # soft_oal.dll, which the game loads as OpenAL32.dll
    ("openal-soft", "openal-soft-1.25.2-bin.zip", "https://openal-soft.org/openal-binaries/openal-soft-1.25.2-bin.zip",
     "67a0c4b800bd860c93c04f38caf8cbe4875f9c84700ac430efc451f70e265434"),
    # and Normal|x64's user tracks: FFmpeg 8.1.4's LGPL shared build for 64-bit Windows from BtbN's FFmpeg-Builds (the
    # GitHub release's sha256), for the Linux port's FFmpeg decoder in place of QuickTime (.aac, .m4a, .mov, .mp3):
    # avformat, avcodec, avutil and swresample's headers, import libraries and DLLs
    ("ffmpeg-win64", "ffmpeg-n8.1.4-win64-lgpl-shared-8.1.zip",
     "https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/autobuild-2026-12-02-15-56/"
     "ffmpeg-n8.1.4-win64-lgpl-shared-8.1.zip",
     "0bb240b7edbdc115c647ae84164180412c0efa47fadffd2ba4ab70119f7d8bbd"),
    # zlib, libpng, libjpeg, libogg and libvorbis aren't downloaded: their releases' files are committed in thirdparty/
    # (docs/third-party.md)
]
TRIES = 5


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def download(url, part):
    """Appends what's left of url to part, from its size on: where the server won't send a range, from the start."""
    done = os.path.getsize(part) if os.path.exists(part) else 0
    request = urllib.request.Request(url, headers={"User-Agent": "fetch-deps"})
    if done:
        request.add_header("Range", f"bytes={done}-")
    try:
        response = urllib.request.urlopen(request, timeout=60)
    except urllib.error.HTTPError as e:
        if e.code == 416 and done:
            return  # nothing left to send: it's all in part
        raise
    with response:
        if done and response.status != 206:
            done = 0
        total = response.headers.get("Content-Length")
        total = int(total) + done if total else None
        shown = time.monotonic()
        with open(part, "ab" if done else "wb") as f:
            for block in iter(lambda: response.read(1 << 20), b""):
                f.write(block)
                done += len(block)
                if time.monotonic() - shown > 5:
                    shown = time.monotonic()
                    print(f"  {done >> 20} MB" + (f" of {total >> 20} MB" if total else ""), flush=True)


def fetch(folder, name, url, wanted):
    """Gets deps/<folder>/<name> and checks it. Returns whether it's the file wanted."""
    directory = os.path.join(ROOT, "deps", *folder.split("/"))
    path = os.path.join(directory, name)
    os.makedirs(directory, exist_ok=True)
    if os.path.exists(path):
        if sha256(path) == wanted:
            print(f"deps/{folder}/{name}: OK")
            return True
        print(f"deps/{folder}/{name} isn't the file wanted, fetching it again")
        os.remove(path)
    part = path + ".part"
    print(f"fetching {name} from {url}", flush=True)
    for attempt in range(1, TRIES + 1):
        try:
            download(url, part)
            break
        except (OSError, urllib.error.URLError) as e:
            print(f"  {e}" + (", trying again" if attempt < TRIES else ""), flush=True)
            time.sleep(5 * attempt)
    else:
        return False
    found = sha256(part)
    if found != wanted:
        os.remove(part)
        print(f"deps/{folder}/{name}: FAILED, its sha256 is {found}, not {wanted}")
        return False
    shutil.move(part, path)
    print(f"deps/{folder}/{name}: OK")
    return True


def main():
    files = FILES
    failed = [f"deps/{folder}/{name}" for folder, name, url, wanted in files if not fetch(folder, name, url, wanted)]
    if failed:
        sys.exit(f"{len(failed)} of {len(files)} files not fetched: {', '.join(failed)}")
    print(f"{len(files)} files fetched and checked: tools/extract-deps.sh unpacks them")


if __name__ == "__main__":
    main()
