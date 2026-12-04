# mutate_panel.py's builds (v660; build() moved here from it as it stood, but for its folder): a build folder of its
# own, without link-time optimisation (Platform.cmake's VSE_NO_LTO) and installing no plugin, so a planted error's
# relink of its test takes seconds, not the 38 s the plugin's own build takes to optimise the whole program again.
# Configured on its first use, whose build is whole; the plugin's own build/plugin is never touched.
import os, subprocess

XCODE = '/Applications/Xcode.app/Contents/Developer'
SDK = os.environ.get('SDK', XCODE + '/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk')
TC = XCODE + '/Toolchains/XcodeDefault.xctoolchain/usr/bin'
BUILD = 'build/plugin-plants'
SETTINGS = ['-DCMAKE_BUILD_TYPE=Release', '-DVSE_NO_LTO=ON', '-DVSE_COPY_PLUGIN=OFF',
            '-DCMAKE_C_COMPILER=' + TC + '/clang', '-DCMAKE_CXX_COMPILER=' + TC + '/clang++',
            '-DCMAKE_OSX_SYSROOT=' + SDK]


def configure():   # the folder made once, as notes.txt configures build/plugin but for the two settings above
    if os.path.exists(BUILD + '/CMakeCache.txt'):
        return
    r = subprocess.run(['cmake', '-S', 'plugin', '-B', BUILD, *SETTINGS], capture_output=True, text=True,
                       env=dict(os.environ, SDKROOT=SDK))
    if r.returncode != 0:
        raise SystemExit('mutate_panel: ' + BUILD + ' would not configure: ' + r.stderr[-300:])


def build(targets):   # only those, one after another; the output, or why it failed
    configure()
    r = subprocess.run(['cmake', '--build', BUILD, '--target', *targets, '-j', '10'],
                       capture_output=True, text=True, env=dict(os.environ, SDKROOT=SDK))
    return r.stdout if r.returncode == 0 else 'failed: ' + r.stderr[-300:]


def program(name):   # a test program built there
    return BUILD + '/' + name
