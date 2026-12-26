#!/usr/bin/env python3
"""Build packages/suble/NOTICES.txt, the licence texts that travel with a Windows build of Suble.

The Windows build links its libraries statically into suble.exe, apart from Qt, which windeployqt
copies in beside it as DLLs. Each of those libraries, and the third-party code Qt carries inside its
own DLLs, asks for its licence text or a notice to go with the binaries; this gathers them, pinned to
the versions the build uses. Run it again after changing a version below (the wraps in subprojects/,
or the Qt version in .github/workflows/suble-spike.yml), then commit the result:

    python3 tools/make-notices.py

It downloads the texts with curl, from the projects' own repositories at the pinned versions and from
SPDX's canonical licence texts.
"""

import json
import pathlib
import posixpath
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / 'packages' / 'suble' / 'NOTICES.txt'
SOURCE = 'https://github.com/Takcsik24/Suble'

GH = 'https://raw.githubusercontent.com'
SPDX = GH + '/spdx/license-list-data/main/text'
QT_VERSION = '6.8.3'
QT = f'{GH}/qt/qtbase/v{QT_VERSION}'

# The libraries in the Windows build, at the versions its wraps pin.
LIBRARIES = [
    dict(name='Qt', version=QT_VERSION,
         licence='GNU Lesser General Public License version 3, which builds on the GNU General Public '
                 'License version 3; both texts follow, as the LGPL asks',
         copyright=['Copyright (C) The Qt Company Ltd. and other contributors.'],
         how='Separate libraries: the Qt6*.dll files and the plugin folders beside suble.exe. They may be '
             'replaced with another build of the same Qt version.',
         source=f'https://download.qt.io/archive/qt/{QT_VERSION.rsplit(".", 1)[0]}/{QT_VERSION}/single/',
         texts=[SPDX + '/LGPL-3.0-only.txt']),
    dict(name='libass', version='0.17.5', licence='ISC License',
         how='Linked into suble.exe.', texts=[GH + '/libass/libass/0.17.5/COPYING']),
    dict(name='HarfBuzz', version='14.5.1', licence='MIT License ("Old MIT")',
         how='Linked into suble.exe.', texts=[GH + '/harfbuzz/harfbuzz/14.5.1/COPYING']),
    dict(name='FriBidi', version='1.0.17', licence='GNU Lesser General Public License version 2.1 or later',
         copyright=['Copyright (C) 2004 Sharif FarsiWeb, Inc', 'Copyright (C) 2001,2002 Behdad Esfahbod',
                    'Copyright (C) 1999,2000 Dov Grobgeld'],
         how='Linked into suble.exe statically; see "Where to get the source" for replacing it.',
         source='https://github.com/fribidi/fribidi/tree/v1.0.17',
         texts=[GH + '/fribidi/fribidi/v1.0.17/COPYING']),
    dict(name='GNU libiconv', version='1.13',
         licence='GNU Library General Public License version 2 or later (its library; the iconv program, '
                 'which Suble does not ship, is under the GPL)',
         copyright=['Copyright (C) 1999-2003, 2005-2006, 2008-2009 Free Software Foundation, Inc.'],
         how='Linked into suble.exe statically; see "Where to get the source" for replacing it. Its source is '
             'in Suble\'s own, under subprojects/iconv.',
         texts=['subprojects/iconv/COPYING.LIB']),
    dict(name='FreeType', version='2.14.3',
         licence='The FreeType Project License (FreeType is under the FTL or the GPL version 2; Suble uses it '
                 'under the FTL)',
         credit='Portions of this software are copyright \u00a9 2026 The FreeType Project '
                '(https://freetype.org). All rights reserved.',
         how='Linked into suble.exe.',
         texts=[GH + '/freetype/freetype/VER-2-14-3/LICENSE.TXT', GH + '/freetype/freetype/VER-2-14-3/docs/FTL.TXT']),
    dict(name='ICU', version='67.1', licence='ICU License (the Unicode License and the third-party licences ICU '
                                             'carries, all in the text below)',
         how='Linked into suble.exe.', texts=[GH + '/unicode-org/icu/release-67-1/icu4c/LICENSE']),
    dict(name='Hunspell', version='1.7.2',
         licence='Mozilla Public License version 1.1 (Hunspell is under the MPL 1.1, the GPL 2 or the LGPL 2.1; '
                 'Suble uses it under the MPL 1.1)',
         how='Linked into suble.exe. Its source code is available from '
             'https://github.com/hunspell/hunspell/releases/tag/v1.7.2 under the MPL 1.1. Hunspell is based on '
             'MySpell, whose licence asks for its notice in binary distributions too; both files follow, then '
             'the MPL 1.1.',
         texts=[GH + '/hunspell/hunspell/v1.7.2/license.hunspell', GH + '/hunspell/hunspell/v1.7.2/license.myspell',
                GH + '/hunspell/hunspell/v1.7.2/COPYING.MPL']),
    # Automation, at the commit subprojects/luajit.wrap pins
    dict(name='LuaJIT', version='2.1 (04dca79)',
         licence='MIT License (LuaJIT carries code from Lua 5.1, under the MIT License too; the text below '
                 'gives both)',
         how='Linked into suble.exe, for Automation.',
         texts=[GH + '/LuaJIT/LuaJIT/04dca7911ea255f37be799c18d74c305b921c1a6/COPYRIGHT']),
    dict(name='LPeg', version='0.10', licence='MIT License',
         copyright=['Copyright (C) 2007 Lua.org, PUC-Rio.'],
         how='Linked into suble.exe, as part of Aegisub\'s Lua support (libaegisub/lua/modules/lpeg.c), which '
             'scripts reach as the "re" module.',
         texts=[SPDX + '/MIT.txt']),
]

# Qt's own third-party code, by the folder of its qt_attribution.json in qtbase. Qt says to acknowledge
# what you ship; Suble ships Qt Core, Qt GUI, Qt Widgets and Qt Network on Windows (x64).
QT_ATTRIBUTIONS = [
    'src/3rdparty/blake2', 'src/3rdparty/double-conversion', 'src/3rdparty/easing', 'src/3rdparty/md4',
    'src/3rdparty/md5', 'src/3rdparty/pcre2', 'src/3rdparty/rfc6234', 'src/3rdparty/sha1', 'src/3rdparty/sha3',
    'src/3rdparty/siphash', 'src/3rdparty/tinycbor', 'src/3rdparty/zlib', 'src/corelib/mimetypes/3rdparty',
    'src/corelib/text',
    'src/3rdparty/D3D12MemoryAllocator', 'src/3rdparty/VulkanMemoryAllocator', 'src/3rdparty/freetype',
    'src/3rdparty/harfbuzz-ng', 'src/3rdparty/iaccessible2', 'src/3rdparty/icc', 'src/3rdparty/libjpeg',
    'src/3rdparty/libpng', 'src/3rdparty/md4c', 'src/3rdparty/wintab', 'src/gui/opengl', 'src/gui/painting',
    'src/gui/rhi', 'src/gui/text', 'src/gui/vulkan',
    'src/3rdparty/libpsl',
]
# Not in a Windows x64 build, by Qt's own usage notes: forkfd is Unix only, the Core Foundation event
# dispatcher macOS only, xcb-xinput X11 only, pixman "Used in Qt GUI on ARM NEON".
QT_NOT_ON_WINDOWS = {'forkfd', 'qeventdispatcher_cf', 'xcb-xinput', 'pixman'}

# A licence text for the components whose attribution names none of its own.
QT_STANDARD_TEXT = {
    'Apache-2.0': 'Apache License 2.0 (section 4)',
    'Unicode-3.0': 'Unicode License v3 (section 5)',
}
QT_NOTICE_IN_SOURCE = {
    'wintab': 'The text and information contained in this file may be freely used,\n'
              'copied, or distributed without compensation or licensing restrictions.\n\n'
              'This file is copyright 1991-1998 by LCS/Telegraphics.',
}
QT_PUBLIC_DOMAIN = {'md4', 'md5', 'sha1', 'siphash'}


def fetch(url):
    if not url.startswith('https://'):   # a file in Suble's own tree
        return (ROOT / url).read_text(encoding='utf-8').replace('\r\n', '\n').strip('\n')
    done = subprocess.run(['curl', '-sSfL', url], capture_output=True)
    if done.returncode != 0:
        sys.exit(f'could not fetch {url}: {done.stderr.decode(errors="replace").strip()}')
    return done.stdout.decode('utf-8', errors='replace').replace('\r\n', '\n').strip('\n')


def rule(char='='):
    return char * 78


def heading(title, char='='):
    return f'{title}\n{rule(char)[:max(len(title), 3)]}'


def as_list(value):
    if not value:
        return []
    return value if isinstance(value, list) else [value]


def main():
    parts = []
    parts.append(heading('Suble: notices and licences', '='))
    parts.append(
        'Suble is free software under the 3-clause BSD licence (section 1). It is a fork of Aegisub, and a\n'
        'Windows build of it includes the libraries in section 2 and the third-party code that Qt carries\n'
        'inside its own libraries (section 3), each under its own licence. Their licence texts follow, as\n'
        'they ask of a program given out in built form.')
    parts.append(heading('Where to get the source', '-'))
    parts.append(
        f'Suble\'s source code, with the exact versions of the libraries it is built with and the scripts\n'
        f'that build it: {SOURCE}\n\n'
        'FriBidi and GNU libiconv are linked into suble.exe statically. Their licence, the GNU LGPL, lets\n'
        'you use a version of them changed by you instead: get Suble\'s source above, put your version of\n'
        'the library in place of the one under subprojects/, and build Suble again with\n'
        'tools/build-windows.ps1. Qt is used as separate libraries, the Qt6*.dll files beside suble.exe,\n'
        'which can be replaced with another build of the same Qt version; Qt\'s source is given in 2.1.')

    contents = ['1  Suble and Aegisub', '2  Libraries']
    contents += [f'   2.{i} {lib["name"]} {lib["version"]}' for i, lib in enumerate(LIBRARIES, 1)]
    contents += ['3  Third-party code inside Qt ' + QT_VERSION, '4  Apache License 2.0', '5  Unicode License v3']
    parts.append(heading('Contents', '-'))
    parts.append('\n'.join(contents))

    # 1
    parts.append(rule())
    parts.append(heading('1  Suble and Aegisub', '='))
    parts.append((ROOT / 'LICENCE').read_text(encoding='utf-8').strip('\n'))

    # 2
    parts.append(rule())
    parts.append(heading('2  Libraries', '='))
    parts.append('The English spell-checking dictionary that comes with Suble is under its own licence, which is\n'
                 'in dictionaries/README_en_US.txt beside it.')
    for i, lib in enumerate(LIBRARIES, 1):
        parts.append(heading(f'2.{i} {lib["name"]} {lib["version"]}', '-'))
        lines = [f'Licence: {lib["licence"]}', lib['how']]
        if lib.get('source'):
            lines.append(f'Source: {lib["source"]}')
        lines += lib.get('copyright', [])
        if lib.get('credit'):
            lines.append(lib['credit'])
        parts.append('\n'.join(lines))
        for url in lib['texts']:
            parts.append(fetch(url))

    # 3
    parts.append(rule())
    parts.append(heading(f'3  Third-party code inside Qt {QT_VERSION}', '='))
    parts.append(
        f'Qt\'s libraries carry code from other projects. These are the pieces in the parts of Qt that\n'
        f'Suble ships on Windows (Qt Core, Qt GUI, Qt Widgets, Qt Network and their plugins), as Qt\'s own\n'
        f'qt_attribution.json files in qtbase {QT_VERSION} give them. Qt lists them all at\n'
        f'https://doc.qt.io/qt-6.8/licenses-used-in-qt.html')
    n = 0
    for folder in QT_ATTRIBUTIONS:
        entries = json.loads(fetch(f'{QT}/{folder}/qt_attribution.json'), strict=False)
        for entry in entries if isinstance(entries, list) else [entries]:
            if entry['Id'] in QT_NOT_ON_WINDOWS:
                continue
            n += 1
            title = entry['Name'] + (f' {entry["Version"]}' if entry.get('Version') else '')
            parts.append(heading(f'3.{n} {title}', '-'))
            lines = [f'Licence: {entry.get("License", entry.get("LicenseId"))}']
            if entry.get('QtUsage'):
                lines.append('In Qt: ' + ' '.join(entry['QtUsage'].split()))
            lines += as_list(entry.get('Copyright'))
            if entry['Id'] == 'libjpeg':
                lines.append('This software is based in part on the work of the Independent JPEG Group.')
            parts.append('\n'.join(lines))
            files = entry.get('LicenseFiles') or as_list(entry.get('LicenseFile'))
            if files:
                for name in files:
                    parts.append(fetch(f'{QT}/{posixpath.normpath(posixpath.join(folder, name))}'))
            elif entry['Id'] in QT_NOTICE_IN_SOURCE:
                parts.append(QT_NOTICE_IN_SOURCE[entry['Id']])
            elif entry['Id'] in QT_PUBLIC_DOMAIN:
                parts.append('Given to the public domain, or under the Creative Commons Zero dedication: '
                             'no conditions.')
            elif entry.get('LicenseId') in QT_STANDARD_TEXT:
                parts.append(f'The licence text is in {QT_STANDARD_TEXT[entry["LicenseId"]]}.')
            else:
                sys.exit(f'no licence text for {entry["Id"]}')

    # 4, 5
    parts.append(rule())
    parts.append(heading('4  Apache License 2.0', '='))
    parts.append(fetch(SPDX + '/Apache-2.0.txt'))
    parts.append(rule())
    parts.append(heading('5  Unicode License v3', '='))
    parts.append(fetch(SPDX + '/Unicode-3.0.txt'))

    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text('\n\n'.join(parts) + '\n', encoding='utf-8')
    print(f'{OUT.relative_to(ROOT)}: {len(LIBRARIES)} libraries, {n} pieces of Qt, '
          f'{OUT.stat().st_size // 1024} KB')


if __name__ == '__main__':
    main()
