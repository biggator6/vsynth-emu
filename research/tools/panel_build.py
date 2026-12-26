# mutate_panel.py's builds (v660; build() moved here from it as it stood, but for its folder): a build folder of its
# own, without link-time optimisation (Platform.cmake's VSE_NO_LTO) and installing no plugin, so a planted error's
# relink of its test takes seconds, not the 38 s the plugin's own build takes to optimise the whole program again.
# Configured at a run's first build (v742: every run's, as a test newer than the folder was no target of its
# makefiles); the folder's first build is whole; the plugin's own build/plugin is never touched.
import functools, math, os, subprocess, sys, tempfile, time

XCODE = '/Applications/Xcode.app/Contents/Developer'
SDK = os.environ.get('SDK', XCODE + '/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk')
TC = XCODE + '/Toolchains/XcodeDefault.xctoolchain/usr/bin'
BUILD = 'build/plugin-plants'
SETTINGS = ['-DCMAKE_BUILD_TYPE=Release', '-DVSE_NO_LTO=ON', '-DVSE_COPY_PLUGIN=OFF',
            '-DCMAKE_C_COMPILER=' + TC + '/clang', '-DCMAKE_CXX_COMPILER=' + TC + '/clang++',
            '-DCMAKE_OSX_SYSROOT=' + SDK]


@functools.cache   # once a run
def configure():   # as notes.txt configures build/plugin but for the two settings above
    r = subprocess.run(['cmake', '-S', 'plugin', '-B', BUILD, *SETTINGS], capture_output=True, text=True,
                       env=dict(os.environ, SDKROOT=SDK))
    if r.returncode != 0:
        raise SystemExit('mutate_panel: ' + BUILD + ' would not configure: ' + r.stderr[-300:])


def build(targets):   # only those, one after another; the output, or why it failed
    configure()
    r = subprocess.run(['cmake', '--build', BUILD, '--target', *targets, '-j', '10'],
                       capture_output=True, text=True, env=dict(os.environ, SDKROOT=SDK))
    past_this_second()
    return r.stdout if r.returncode == 0 else 'failed: ' + r.stderr[-300:]


# The folder's make (/usr/bin/make, GNU make 3.81) compares file times to the whole second: a source written in the
# second its object was built in is "up to date".  A plant's cycle here takes seconds, so the next plant or restore
# could share that second and its build be skipped, the test then running the plant before or none (v660, continued;
# workflow-bugs.md, 2026-12-04).  So a build ends in a later second than every file it wrote.
def past_this_second():
    now = time.time()
    time.sleep(math.floor(now) + 1 - now + 0.01)


# --selftest: the folder's make on a two-line Makefile.  A write in the second of the build before it is missed (the
# fault, seen red), and one after past_this_second() is built.  0 when both hold.
def selftest():
    with tempfile.TemporaryDirectory() as d:
        source, built = os.path.join(d, 'in'), os.path.join(d, 'out')
        with open(os.path.join(d, 'Makefile'), 'w') as f:
            f.write('out: in\n\tcp in out\n')

        def make(text, wait):   # the source written, built, and what the build holds
            with open(source, 'w') as f:
                f.write(text)
            subprocess.run(['make', '-s', '-C', d], check=True, capture_output=True)
            if wait:
                past_this_second()
            with open(built) as f:
                return f.read()

        past_this_second()   # at a second's start, so the next two writes share it
        missed = make('1', False) == '1' and make('2', False) == '1'
        past_this_second()   # out of the red case's second
        seen = make('3', True) == '3' and make('4', True) == '4'
    print('panel_build selftest: same second missed', missed, '| after the wait built', seen)
    return 0 if missed and seen else 1


if __name__ == '__main__' and '--selftest' in sys.argv:
    sys.exit(selftest())


def program(name):   # a test program built there
    return BUILD + '/' + name
