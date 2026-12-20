"""Build and package Harmonic Thread for the native Schwung sound-generator ABI."""
import argparse
import os
from pathlib import Path
import subprocess
import tarfile


def package(binary, juce, abi_license):
    here = Path(__file__).resolve().parent
    assets = [(asset.name, asset) for asset in (binary, here / 'module.json', here / 'ui.js', here / 'help.json',
                                               here / 'README.md', here.parent / 'LICENSE')]
    assets.append(('JUCE-LICENSE.md', juce / 'LICENSE.md'))
    assets.append(('SCHWUNG-LICENSE.md', abi_license))
    for _, asset in assets:
        if not asset.is_file():
            raise FileNotFoundError(asset)
    result = binary.with_name('harmonic-thread-module.tar.gz')
    with tarfile.open(result, 'w:gz') as archive:
        for name, asset in assets:
            info = archive.gettarinfo(asset, arcname=f'harmonic-thread/{name}')
            info.mode = 0o644
            info.uid = info.gid = 0
            info.uname = info.gname = ''
            with asset.open('rb') as source:
                archive.addfile(info, source)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--juce', type=Path, required=True, help='Pinned JUCE checkout')
    parser.add_argument('--abi', type=Path, required=True, help='Directory containing Schwung plugin_api_v1.h')
    parser.add_argument('--out', type=Path, required=True, help='Build directory outside the source checkout')
    parser.add_argument('--zig', default='zig', help='Zig executable')
    parser.add_argument('--test', action='store_true', help='Build the separate native device ABI test executable')
    args = parser.parse_args()
    here = Path(__file__).resolve().parent
    root = here.parent
    studio = args.out.resolve()
    modules = args.juce.resolve() / 'modules'
    abi = args.abi.resolve()
    abi_license = abi / 'LICENSE'
    if not abi_license.is_file():
        abi_license = abi.parent.parent / 'LICENSE'
    if studio == root or root in studio.parents:
        parser.error('--out must be outside the source checkout')
    if not (modules / 'juce_core' / 'juce_core.cpp').is_file() or not (abi / 'plugin_api_v1.h').is_file():
        parser.error('the JUCE modules and plugin_api_v1.h must exist')
    if not abi_license.is_file():
        parser.error('the Schwung licence must accompany its ABI header')
    studio.mkdir(parents=True, exist_ok=True)
    if Path(args.zig).is_file():
        args.zig = str(Path(args.zig).resolve())

    environment = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(studio / 'zig-global'),
                       ZIG_LOCAL_CACHE_DIR=str(studio / 'zig-local'),
                       TMP=str(studio), TEMP=str(studio), TMPDIR=str(studio))
    compiler = [args.zig, 'c++', '-target', 'aarch64-linux-gnu.2.34']

    def run(flags):
        subprocess.run(compiler + flags, check=True, cwd=studio, env=environment)

    flags = ['-std=c++17', '-O2', '-DNDEBUG', '-fPIC', '-fvisibility=hidden', '-ffunction-sections',
             '-fdata-sections', '-Wno-date-time', f'-I{modules}', f'-I{abi}',
             '-DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1', '-DJUCE_USE_CURL=0',
             '-DJUCE_USE_FLAC=0', '-DJUCE_USE_OGGVORBIS=0', '-DJUCE_USE_CDREADER=0', '-DJUCE_USE_CDBURNER=0']
    sources = [here / 'Module.cpp', modules / 'juce_core' / 'juce_core_CompilationTime.cpp']
    sources.extend(modules / name / f'{name}.cpp' for name in
                   ('juce_core', 'juce_audio_basics', 'juce_audio_formats', 'juce_dsp'))
    objects = []
    for source in sources:
        obj = studio / f'{source.stem}.o'
        run(flags + ['-c', str(source), '-o', str(obj)])
        objects.append(str(obj))

    binary = studio / 'dsp.so'
    # The embedded C++ runtime registers an exit callback. The Move must keep its
    # code mapped after dlclose even though every instance is destroyed normally.
    run(['-shared', '-Wl,--gc-sections,--no-undefined,-s,-z,nodelete', *objects, '-o', str(binary)])
    if args.test:
        run(['-std=c++17', '-O2', f'-I{abi}', str(here / 'TestModule.cpp'), '-ldl', '-o', str(studio / 'test-module')])

    print(package(binary, modules.parent, abi_license))


if __name__ == '__main__':
    main()
