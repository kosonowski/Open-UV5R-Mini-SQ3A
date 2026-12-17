#!/usr/bin/env python3
"""Make the web builder and flasher site (docs/WEB-FLASHER.md) in build/site/, ready to serve or publish.

  python web/tools/mksite.py [--toolchain-wasm DIR] [--sdk build/sdk] [--builtins PATH] [-o build/site]

What goes in (all of it may be published; nothing from Baofeng):
  web/                    the page and its scripts (ours)
  versions/               the firmware sources (ours) of each release (tag) and recent commits, read from git:
                          index.json (what there is), <sha>.json (that commit's build files: Makefile, *.mk, src/).
                          Any other commit the page fetches from GitHub itself.
  sdk/                    JieLi's cpu.a, media.a, btctrler.a and their LICENSE (Apache-2.0; docs/THIRD-PARTY.md)
  apps/                   our apps that aren't part of a build: index.json (their sources and manifests) and pictures/, from a clone of
                          github.com/MegaTheLEGEND/UV-5R-Mini-Apps (--apps)
  market/                 our apps, built from those sources (index.json, <sha>/<id>.bin; web/tools/mkmarket.mjs)
  toolchain/              llvm.wasm (pi32v2-llvm's clang + ld.lld + llvm-objcopy, web/toolchain/build-wasm.sh),
                          the compiler's headers and compiler-rt's builtins, with LLVM's LICENSE.TXT
The stock .ufw and MM9PDY's to-stock patch are NOT included: the user loads their own in the page.
"""
import argparse
import glob
import gzip
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys

from repeater_catalog import render_catalog

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SKINS = os.path.join(ROOT, 'apps', 'sq3a', 'skins')
REPEATERS = os.path.join(ROOT, 'apps', 'sq3a', 'repeaters')
REPEATER_SNAPSHOT = os.path.join(ROOT, 'web', 'data', 'repeaters.json')


def parse_features(path):
    """features.mk -> [{name, default, help, values?}] in file order; help = the comment block above the switch."""
    out, comment = [], []
    for line in open(path, encoding='utf-8'):
        s = line.rstrip('\n')
        m = re.match(r'^([A-Z_]+)\s*\?=\s*(\d+)', s)
        if m:
            if comment and comment[0].startswith('Apps (MENU'):     # the Apps section's intro, not this switch's
                ends = [i for i, c in enumerate(comment) if 'section itself goes' in c]
                comment = comment[ends[0] + 1:] if ends else comment
            help_ = ' '.join(comment)
            item = {'name': m.group(1), 'default': int(m.group(2)), 'help': help_}
            if item['name'] == 'REGION':
                item['values'] = {'0': 'chosen in the menu', '1': 'US', '2': 'EU/UK', '3': 'AU'}
            elif item['name'] == 'DEFAULT_LANGUAGE':
                item['values'] = {'0': 'English', '1': 'Polski'}
            elif item['name'] == 'DEFAULT_BOOT_SCREEN':
                item['values'] = {'0': 'Text', '1': 'Custom picture', '2': 'Project logo', '3': 'Main screen'}
            elif item['name'] == 'DEFAULT_S_METER':
                item['values'] = {'0': 'Off', '1': 'S + dBm', '2': 'S', '3': 'dBm'}
            elif item['name'] == 'DEFAULT_VFO_ICONS':
                item['values'] = {'0': 'Classic', '1': 'Subtle', '2': 'Off'}
            elif item['name'] == 'DEFAULT_WATCH_MODE':
                item['values'] = {'0': 'Keep radio mode', '1': 'Single VFO', '2': 'Two VFOs', '3': 'Dual Watch', '4': 'Multiwatch VFO-B'}
            out.append(item)
            comment = []
        elif s.startswith('#'):
            t = s.lstrip('#').strip()
            if t:
                comment.append(t)
            else:
                comment = []
        elif not s.strip():
            comment = []
    return out


# What a build needs from a commit: the Makefile and the .mk files at the top, the sources and the linker script
BUILD_EXT = ('.c', '.h', '.S', '.s', '.ld', '.inc', '.mk')


def is_build_file(path):
    if '/' not in path:
        return path == 'Makefile' or path.endswith('.mk')
    return path.startswith(('src/', 'apps/sq3a/battery/', 'apps/sq3a/repeaters/', 'apps/sq3a/weather/', 'apps/sq3a/heard/')) and path.endswith(BUILD_EXT)


def git(*args, **kw):
    return subprocess.run(['git'] + list(args), cwd=ROOT, capture_output=True, check=True, **kw).stdout


def commit_files(sha):
    """{path: text} of the build files at a commit."""
    paths = []
    for line in git('ls-tree', '-r', sha).decode('utf-8', 'replace').splitlines():
        meta, path = line.split('\t', 1)
        mode, kind, obj = meta.split()
        if kind == 'blob' and mode != '120000' and is_build_file(path):
            paths.append((path, obj))
    data = git('cat-file', '--batch', input=''.join(o + '\n' for _, o in paths).encode())
    files, i = {}, 0
    for path, obj in paths:
        nl = data.index(b'\n', i)
        size = int(data[i:nl].split()[2])
        files[path] = data[nl + 1:nl + 1 + size].decode('utf-8', 'replace')
        i = nl + 1 + size + 1
    return files


def features_of(files):
    """parse_features of a commit's features.mk text ([] without one)."""
    text = files.get('features.mk')
    if text is None:
        return []
    tmp = os.path.join(ROOT, 'build', 'features-%d.mk' % os.getpid())
    os.makedirs(os.path.dirname(tmp), exist_ok=True)
    with open(tmp, 'w', encoding='utf-8', newline='') as f:
        f.write(text)
    try:
        return parse_features(tmp)
    finally:
        os.unlink(tmp)


def repo_name():
    if os.environ.get('GITHUB_REPOSITORY'):
        return os.environ['GITHUB_REPOSITORY']
    try:
        url = git('remote', 'get-url', 'origin', text=True).strip()
    except subprocess.CalledProcessError:
        return ''
    m = re.search(r'github\.com[:/]([^/]+/[^/]+?)(\.git)?$', url)
    return m.group(1) if m else ''


def toolchain_id(wasm):
    """A short id for a compiler build (llvm.wasm's SHA-256): the page puts it in every build name it makes, so a build
    can say which compiler made it (web/lib/versions.js buildName)."""
    h = hashlib.sha256()
    with open(wasm, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()[:8]


def add_release_labels(releases):
    path = os.path.join(ROOT, 'web', 'data', 'release-labels.json')
    with open(path, encoding='utf-8') as f:
        labels = json.load(f)
    for release in releases:
        tag = release['tag']
        if release.get('edition') == 'SQ3A':
            label = labels.get(tag, tag if re.fullmatch(r'v2\.\d+\.\d+', tag) else None)
            if label:
                release['label'] = label


def make_versions(out, recent, toolchain='', toolchains=(), installer_head=False):
    """versions/index.json and versions/<sha>.json for every tag, the newest `recent` commits that changed the build
    on any branch, and HEAD. -> the index"""
    vd = os.path.join(out, 'versions')
    os.makedirs(vd)

    def log(*a):
        rows = []
        for line in git('log', '--format=%H%x00%cs%x00%ct%x00%s', *a, text=True).splitlines():
            sha, date, t, subj = line.split('\x00', 3)
            rows.append({'sha': sha, 'date': date, 'time': int(t), 'subject': subj})
        return rows
    head = git('rev-parse', 'HEAD', text=True).strip()
    with open(os.path.join(ROOT, 'web', 'data', 'release-builds.json'), encoding='utf-8') as f:
        release_builds = json.load(f)
    releases = []
    for tag in git('tag', '--sort=-creatordate', text=True).split():
        row = {'tag': tag, **log('-n', '1', tag + '^{commit}')[0]}
        stamp = release_builds.get(row['sha'], release_builds.get(tag))
        if stamp:
            row['buildStamp'] = stamp
        releases.append(row)
    branches = {}
    for ref in git('for-each-ref', '--format=%(refname)', 'refs/heads', 'refs/remotes/origin', text=True).split():
        name = re.sub(r'^refs/(heads|remotes/origin)/', '', ref)
        if name != 'HEAD':
            branches.setdefault(name, ref)
    commits = {}
    for row in log('-n', str(recent), '--all', '--', 'Makefile', '*.mk', 'src'):
        commits[row['sha']] = row
    for r in releases:
        commits.setdefault(r['sha'], {k: r[k] for k in ('sha', 'date', 'time', 'subject')})
    for ref in [head] + list(branches.values()):     # HEAD and each branch's newest commit
        row = log('-n', '1', ref)[0]
        commits.setdefault(row['sha'], row)
    for name, ref in sorted(branches.items()):      # the branches each commit is on, and which it is the tip of
        tip = git('rev-parse', ref, text=True).strip()
        on = set(git('rev-list', '-n', '500', ref, text=True).split())
        for sha, c in commits.items():
            if sha in on:
                c.setdefault('branches', []).append(name)
            if sha == tip:
                c.setdefault('tips', []).append(name)
    total = 0
    for sha, c in commits.items():
        files = commit_files(sha)
        if 'src/store/sq3a.c' in files:
            c['edition'] = 'SQ3A'
            for release in releases:
                if release['sha'] == sha:
                    release['edition'] = 'SQ3A'
        feats = features_of(files)
        c['switches'] = len(feats)
        c['fw'] = hashlib.sha256(json.dumps(files, sort_keys=True).encode()).hexdigest()[:16]   # the same: nothing to update
        body = json.dumps({'sha': sha, 'files': files, 'features': feats})
        total += len(body)
        with open(os.path.join(vd, sha + '.json'), 'w', encoding='utf-8') as f:
            f.write(body)
    # the newest commits that changed nothing in the build (the site, docs, tests): no file of their own, but listed
    # with `same`, the commit whose firmware they have. A radio built from one (it was HEAD once, or built on a PC)
    # still finds its version after newer commits (1.0.21: "versions/9a191e9....json: 404").
    for row in log('-n', str(recent), '--all'):
        if row['sha'] in commits:
            continue
        src = git('log', '-1', '--format=%H', row['sha'], '--', 'Makefile', '*.mk', 'src', text=True).strip()
        if src in commits:
            commits[row['sha']] = {**row, 'same': src, 'fw': commits[src]['fw'], 'switches': commits[src]['switches']}
            if 'edition' in commits[src]:
                commits[row['sha']]['edition'] = commits[src]['edition']
    add_release_labels(releases)
    index = {'repo': repo_name(), 'head': head, 'built': fw_build(), 'toolchain': toolchain, 'toolchains': list(toolchains),
             'releases': releases,
             'branches': sorted(branches), 'commits': sorted(commits.values(), key=lambda c: c['time'], reverse=True)}
    if installer_head:
        index['installer'] = head
    with open(os.path.join(vd, 'index.json'), 'w', encoding='utf-8') as f:
        json.dump(index, f, indent=1)
    print('versions: %d commits, %d releases, %.1f MB' % (len(commits), len(releases), total / 1e6))
    return index


def skin_palette():
    with open(os.path.join(SKINS, 'palettes.json'), encoding='utf-8') as f:
        skins = json.load(f)
    roles = ('bg', 'bar', 'text', 'dim', 'faint', 'accent', 'info', 'rx', 'tx', 'warn')
    glyphs = str.maketrans({letter: '\\%03o' % (128 + i) for i, letter in enumerate('ĄĆĘŁŃÓŚŹŻ')})
    lines = []
    for skin in skins:
        colors = [f'RGB565(0x{c[1:3]}, 0x{c[3:5]}, 0x{c[5:7]})' for c in (skin['colors'][r] for r in roles)]
        lines.append('{ "%s", "%s", { %s } },' % (skin['pl'].upper().translate(glyphs), skin['en'].upper(), ', '.join(colors)))
    return '\n'.join(lines) + '\n'


def make_changelog(out, index):
    """Render the fork's published release notes in each site language."""
    from mkwiki import convert

    heading = re.compile(r'^## (?:SQ3A Edition )?(S\.\d+\.\d+(?:\.\d+)?|v?\d+\.\d+\.\d+) · [^\n]+\n', re.MULTILINE)

    def tag_number(label):
        if not label.startswith('S.'):
            return label.removeprefix('v')
        parts = label[2:].split('.')
        return '.'.join([parts[0], '0', parts[1]] if len(parts) == 2 else parts)

    localized = {}
    for lang, source in [('pl', 'CHANGELOG.md'), ('en', 'docs/CHANGELOG.en.md')]:
        with open(os.path.join(ROOT, source), encoding='utf-8') as f:
            parts = heading.split(f.read())
        localized[lang] = {tag_number(label): body for label, body in zip(parts[1::2], parts[2::2])}

    releases = []
    for release in index['releases']:
        tag = release['tag']
        if release.get('edition') != 'SQ3A' or not re.fullmatch(r'v\d+\.\d+\.\d+', tag):
            continue
        texts = {}
        for lang, notes in localized.items():
            section = notes.get(tag_number(release.get('label', tag))) or notes.get(tag_number(tag))
            if section is None:
                sys.exit(f'{tag}: missing {lang} changelog')
            first = re.search(r'^### (.+)$', section, re.MULTILINE)
            source_url = f'https://github.com/{index["repo"]}/blob/{tag}/'
            section = re.sub(r'\]\(((?:docs/|testing\.md)[^)\s]*)\)', lambda m: '](' + source_url + m[1] + ')', section)
            _, body, _ = convert('# ' + tag + '\n\n' + section, lang)
            body = re.sub(r'(<h[23]) id="[^"]+"', r'\1', body)
            texts[lang] = {'topic': first[1] if first else release['subject'], 'body': body}
        row = {'tag': tag, 'date': release['date'], 'edition': 'SQ3A', 'notes': texts}
        if 'label' in release:
            row['label'] = release['label']
        releases.append(row)
    releases.sort(key=lambda r: tuple(map(int, r['tag'][1:].split('.'))), reverse=True)
    with open(os.path.join(out, 'changelog.json'), 'w', encoding='utf-8') as f:
        json.dump(releases, f, ensure_ascii=False)


def app_source(directory, name):
    if directory == os.path.join(ROOT, 'apps', 'sq3a', 'meter') and name == 'std_signal.c':
        with open(os.path.join(ROOT, 'src', 'app', name), encoding='utf-8') as f:
            return '#define SQ3A_EXTERNAL_METER 1\n#define SPLIT_IMAGE 1\n' + f.read()
    if directory == SKINS and name == 'palette.h':
        return skin_palette()
    if directory == SKINS and name == 'theme_rules.h':
        directory = os.path.join(ROOT, 'src', 'ui')
    with open(os.path.join(directory, name), encoding='utf-8') as f:
        return f.read()


def make_apps(out, src, repeaters=REPEATER_SNAPSHOT):
    """apps/: the sources and pictures of the apps repository's checked-out commit."""
    ad = os.path.join(out, 'apps')
    os.makedirs(os.path.join(ad, 'pictures'))
    if not os.path.isdir(src):
        sys.exit('missing %s (git clone https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps)' % src)
    try:
        sha, time = subprocess.run(['git', 'show', '-s', '--format=%H %ct', 'HEAD'], cwd=src, capture_output=True, text=True, check=True).stdout.split()
    except subprocess.CalledProcessError:
        sha, time = '', 0
    apps = []
    pics = []
    manifests = {os.path.basename(os.path.dirname(p)): p
                 for p in glob.glob(os.path.join(src, '*', 'manifest.json'))}
    pinned = {name: os.path.join(ROOT, 'apps', 'sq3a', name, 'manifest.json')
              for name in ('aprs', 'battery', 'heard', 'meter', 'repeaters', 'skins', 'weather')}
    manifests.update(pinned)
    for name, p in sorted(manifests.items()):
        d = os.path.dirname(p)
        man = json.load(open(p, encoding='utf-8'))
        if 'sources' in man:                                                 # several files: the first is the one with USER_APP
            names = [os.path.basename(n) for n in man['sources']]
            generated = {}
            if name == 'repeaters':
                man['version'], generated['repeater_db.h'] = render_catalog(
                    repeaters, man['version'])
            apps.append({'path': os.path.basename(d) + '/' + names[0], 'manifest': man,
                         'files': [{'name': n, 'text': generated[n] if n in generated else app_source(d, n)}
                                   for n in names]})
        else:
            code = os.path.join(d, os.path.basename(man['source']))
            apps.append({'path': os.path.basename(d) + '/' + os.path.basename(code), 'code': open(code, encoding='utf-8').read(), 'manifest': man})
        if name in pinned:
            apps[-1]['pinned'] = True
        pic = os.path.join(d, os.path.basename(man.get('picture', '') or 'none'))
        if pic.endswith('.png') and os.path.isfile(pic):
            pics.append(os.path.basename(d) + '.png')
            shutil.copy(pic, os.path.join(ad, 'pictures', pics[-1]))
    with open(os.path.join(ad, 'index.json'), 'w', encoding='utf-8') as f:
        json.dump({'sha': sha, 'time': int(time), 'pictures': pics, 'apps': apps}, f)
    print('apps: %d from %s' % (len(apps), sha[:7] or 'a folder'))


def fw_build():
    try:
        return subprocess.run(['git', 'describe', '--always', '--dirty', '--abbrev=7'], cwd=ROOT,
                              capture_output=True, text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return 'dev'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('-o', '--out', default=os.path.join(ROOT, 'build', 'site'))
    ap.add_argument('--toolchain-wasm', default=os.path.expanduser('~/wasm/out'),
                    help='folder with llvm.wasm and clang-include/ (web/toolchain/build-wasm.sh)')
    ap.add_argument('--recent', type=int, default=40, help='recent commits to include, besides every tag and HEAD')
    ap.add_argument('--repeaters', default=REPEATER_SNAPSHOT, help='shared offline FM catalogue snapshot')
    ap.add_argument('--installer-head', action='store_true', help='select this checkout as the installer default')
    ap.add_argument('--sdk', default=os.path.join(ROOT, 'build', 'sdk'))
    ap.add_argument('--builtins', help='pi32v2 libclang_rt.builtins.a (default: from --llvm-release)')
    ap.add_argument('--llvm-release', default='E:/toolchains/pi32v2-llvm',
                    help='an unpacked pi32v2-llvm release (for the builtins and LICENSE.TXT)')
    ap.add_argument('--apps', default=os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps'),
                    help='a clone of UV-5R-Mini-Apps')
    ap.add_argument('--toolchain-keep', action='append', default=[], metavar='DIR',
                    help='an older compiler (a --toolchain-wasm folder, e.g. a kept ~/wasm/out): copied to '
                         'toolchain/<id>/ so the page can rebuild the radios it built')
    ap.add_argument('--no-market', action='store_true', help='leave the ready-built apps out (they need node)')
    a = ap.parse_args()
    out = a.out
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)

    # the page
    for p in glob.glob(os.path.join(ROOT, 'web', '**', '*'), recursive=True):
        rel = os.path.relpath(p, os.path.join(ROOT, 'web'))
        if os.path.isfile(p) and not rel.startswith(('tools' + os.sep, 'toolchain' + os.sep)):
            os.makedirs(os.path.dirname(os.path.join(out, rel)), exist_ok=True)
            shutil.copy(p, os.path.join(out, rel))

    if os.path.abspath(a.repeaters) != REPEATER_SNAPSHOT:
        shutil.copyfile(a.repeaters, os.path.join(out, 'data', 'repeaters.json'))

    # the files the page keeps for offline use (web/sw.js SHELL): a missing one is a broken site
    for rel in ('remote.html', 'style.css', 'site.css', 'theme.js', 'lib/site.js', 'app.webmanifest', 'cps.js', 'lib/cps.js', 'lib/repeaters.js',
                'data/repeaters.json', 'img/app-192.png'):
        if not os.path.exists(os.path.join(out, rel)):
            sys.exit('the page is missing %s' % rel)

    # the wiki (wiki/*.md): Markdown to pages at wiki/, shaped like the page
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

    # the compiler's id, in every build name the page makes, and the older ones kept for rebuilding old radios
    wasm = os.path.join(a.toolchain_wasm, 'llvm.wasm')
    if not os.path.exists(wasm):
        sys.exit('missing %s (sh web/toolchain/build-wasm.sh)' % wasm)
    tc_id = toolchain_id(wasm)
    keep_tc = []
    for d in a.toolchain_keep:
        w = os.path.join(d, 'llvm.wasm')
        if not os.path.exists(w):
            sys.exit('--toolchain-keep %s: no llvm.wasm in it (a --toolchain-wasm folder)' % d)
        keep_tc.append((toolchain_id(w), w))

    # the firmware sources of each version (from git: commits, not uncommitted changes)
    index = make_versions(out, a.recent, tc_id, [tc_id] + [k for k, _ in keep_tc if k != tc_id],
                          installer_head=a.installer_head)
    make_changelog(out, index)
    meta = {'build': index['built'], 'repo': index['repo'], 'head': index['head']}
    json.dump(meta, open(os.path.join(out, 'meta.json'), 'w', encoding='utf-8'), indent=1)

    make_apps(out, a.apps, a.repeaters)

    # JieLi's libraries with their licence
    os.makedirs(os.path.join(out, 'sdk'))
    for n in ('cpu.a', 'media.a', 'btctrler.a', 'LICENSE.jieli', 'VERSION.txt'):
        src = os.path.join(a.sdk, n)
        if not os.path.exists(src):
            sys.exit('missing %s (sh tools/sdk/fm_libs.sh <sdk clone>)' % src)
        shutil.copy(src, os.path.join(out, 'sdk', n))

    # the toolchain
    tc = os.path.join(out, 'toolchain')
    os.makedirs(tc)
    wasm = os.path.join(a.toolchain_wasm, 'llvm.wasm')
    if not os.path.exists(wasm):
        sys.exit('missing %s (sh web/toolchain/build-wasm.sh)' % wasm)
    with open(wasm, 'rb') as fi, gzip.open(os.path.join(tc, 'llvm.wasm.gz'), 'wb', 9) as fo:
        shutil.copyfileobj(fi, fo)
    hdrs = {}
    inc = os.path.join(a.toolchain_wasm, 'clang-include')
    # only the target-independent C headers (the rest are CUDA, OpenCL and other CPUs' intrinsics)
    keep = re.compile(r'^(__stddef_\w+|__stdarg_\w+|std\w+|float|limits|iso646|inttypes|varargs)\.h$')
    for p in sorted(glob.glob(os.path.join(inc, '*.h'))):
        if not keep.match(os.path.basename(p)):
            continue
        hdrs[os.path.relpath(p, inc).replace('\\', '/')] = open(p, encoding='utf-8', newline='').read()
    json.dump(hdrs, open(os.path.join(tc, 'clang-include.json'), 'w', encoding='utf-8'))
    bl = a.builtins or (glob.glob(os.path.join(a.llvm_release, 'lib', 'clang', '*', 'lib', 'pi32v2',
                                               'libclang_rt.builtins.a')) or [None])[0]
    if not bl:
        sys.exit('no pi32v2 libclang_rt.builtins.a found (--builtins)')
    shutil.copy(bl, os.path.join(tc, 'libclang_rt.builtins.a'))
    shutil.copy(os.path.join(a.llvm_release, 'LICENSE.TXT'), os.path.join(tc, 'LICENSE.TXT'))
    # the older compilers, by id: the page fetches toolchain/<id>/ to rebuild a radio one of them built
    for tid, w in keep_tc:
        if tid == tc_id:
            continue
        od = os.path.join(tc, tid)
        os.makedirs(od)
        with open(w, 'rb') as fi, gzip.open(os.path.join(od, 'llvm.wasm.gz'), 'wb', 9) as fo:
            shutil.copyfileobj(fi, fo)
        shutil.copy(os.path.join(tc, 'clang-include.json'), os.path.join(od, 'clang-include.json'))
        shutil.copy(os.path.join(tc, 'libclang_rt.builtins.a'), os.path.join(od, 'libclang_rt.builtins.a'))
    # the ready-built apps (market/): every app of the newest commit and of each release that has app modules
    node = shutil.which('node')
    if a.no_market or not node:
        print('no market/%s: the Apps page has nothing to install' % ('' if a.no_market else ' (no node)'))
    else:
        # tried three times: node's own JIT sometimes dies on GitHub's runners ("Check failed: jit_page", SIGTRAP)
        for tries in range(3):
            r = subprocess.run([node, os.path.join(ROOT, 'web', 'tools', 'mkmarket.mjs'), out])
            if r.returncode == 0:
                break
            print('mkmarket.mjs ended with %d%s' % (r.returncode, ', again' if tries < 2 else ''))
        else:
            sys.exit('mkmarket.mjs failed three times')
    import mkwiki
    market = os.path.join(out, 'market', 'index.json')
    print('wiki: %d pages' % mkwiki.make(os.path.join(out, 'wiki'), a.apps, market))
    open(os.path.join(out, '.nojekyll'), 'w').close()
    print('site in %s (build %s, %d compiler headers, llvm.wasm.gz %.1f MB)' % (
        out, meta['build'], len(hdrs), os.path.getsize(os.path.join(tc, 'llvm.wasm.gz')) / 1e6))


if __name__ == '__main__':
    main()
