"""Build the real application pipeline unchanged, validate scenes, then measure it."""
from pathlib import Path
import datetime, hashlib, json, os, platform, shlex, subprocess

root = Path(__file__).resolve().parents[3]
assets = Path(__file__).resolve().parent
build = root / 'tmp/research-draw-manager'
core = build / 'core'
build.mkdir(parents=True, exist_ok=True)

def run(command):
    print(shlex.join(map(str, command)), flush=True)
    subprocess.run(list(map(str, command)), cwd=root, check=True)

def hashes():
    return {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in (root / 'src').rglob('*') if p.is_file() and 'build' not in p.parts and '.git' not in p.parts}

source_hashes = hashes()
run(['cmake', '-S', root / 'src', '-B', core, '-DCMAKE_BUILD_TYPE=Release', '-DBUILD_TESTING=OFF'])
run(['cmake', '--build', core, '--target', 'PlanetSystemCore', '-j', '2'])
flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'Qt6Widgets', 'Qt6OpenGLWidgets'], text=True))
commands = []
for name in ['validate_scene', 'benchmark']:
    command = ['c++', '-std=c++20', '-O3', '-DNDEBUG', '-I' + str(root / 'src'),
               str(assets / (name + '.cpp')), str(core / 'libPlanetSystemCore.a'), *flags, '-o', str(build / name)]
    run(command)
    commands.append(command)
run([build / 'validate_scene', build / 'validation.csv'])
started = datetime.datetime.now(datetime.timezone.utc).isoformat()
# Publish raw results only after a fully successful experiment.
pending = build / 'measurements.pending.csv'
run([build / 'benchmark', pending])
assert source_hashes == hashes(), 'Application sources changed during experiment'
os.replace(pending, assets / 'measurements.csv')
environment = {
    'method': 'DrawManager::draw() with FrameReceiver, no Qt image transfer',
    'started_utc': started, 'finished_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
    'system': platform.platform(), 'os_release': Path('/etc/os-release').read_text(),
    'cpu': subprocess.check_output(['lscpu'], text=True), 'memory': Path('/proc/meminfo').read_text(),
    'compiler': subprocess.check_output(['c++', '--version'], text=True),
    'qt_version': subprocess.check_output(['pkg-config', '--modversion', 'Qt6Widgets'], text=True).strip(),
    'compile_commands': commands, 'core_build_type': 'Release',
    'core_compile_flags': (core / 'CMakeFiles/PlanetSystemCore.dir/flags.make').read_text(),
    'measurements_sha256': hashlib.sha256((assets / 'measurements.csv').read_bytes()).hexdigest(),
    'application_sources_unchanged': True,
    'source_sha256': source_hashes,
    'width': 1280, 'height': 720, 'rounds': 3, 'warmup_frames_per_configuration_per_round': 10,
    'measured_frames_per_round': 50, 'clock': 'std::chrono::steady_clock', 'random_seed': 20261206,
    'framebuffer_validation': 'exact vertex and pixel equality for all 24 configurations',
}
(assets / 'environment.json').write_text(json.dumps(environment, ensure_ascii=False, indent=2) + '\n')
print('PASS: full experiment completed; raw results published', flush=True)
