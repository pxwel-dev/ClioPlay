"""Local, user-approved dependency provisioning; never package third-party runtimes."""
import hashlib
import json
import os
import platform
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import venv

SRC = Path(__file__).resolve().parents[1]
TOOLS = SRC / 'navigation-builder/tools'
REQUIREMENTS = SRC / 'navigation-builder/requirements.txt'
NAMES = ('ch_preprocess', 'build_qadj')
CONDA_SPECS = ('python=3.12', 'pip', 'osmium-tool=1.19.1', '7zip=26.06', 'psutil=7.2.2')
CARD_SPEC = 'psutil==7.2.2'


def sha(path):
    with Path(path).open('rb') as f:
        h = hashlib.sha256()
        for chunk in iter(lambda: f.read(1024 * 1024), b''):
            h.update(chunk)
        return h.hexdigest()


def run(args, **kwargs):
    return subprocess.run(list(map(str, args)), check=True, **kwargs)


def python_at(prefix, conda=False):
    return prefix / ('python.exe' if conda and os.name == 'nt' else
                     'Scripts/python.exe' if os.name == 'nt' else 'bin/python')


def clean_env(prefix=None, conda=False):
    env = os.environ.copy()
    for key in ('PYTHONHOME', 'PYTHONPATH', 'CLIOPLAY_PACKAGED', 'CLIOPLAY_NATIVE_DIR',
                'CLIOPLAY_DEPENDENCIES_READY', 'CLIOPLAY_HELPER_CACHE', 'PYTHONOPTIMIZE', 'VIRTUAL_ENV', 'CONDA_PREFIX', 'CONDA_DEFAULT_ENV'):
        env.pop(key, None)
    env.update(PYTHONNOUSERSITE='1', PYTHONUTF8='1')
    if prefix is not None:
        paths = ([prefix, prefix/'Library/mingw-w64/bin', prefix/'Library/usr/bin',
                  prefix/'Library/bin', prefix/'Scripts', prefix/'bin'] if conda and os.name == 'nt'
                 else [prefix/('Scripts' if os.name == 'nt' else 'bin')])
        env['PATH'] = os.pathsep.join([*map(str, paths), env.get('PATH', '')])
        if conda:
            env['CONDA_PREFIX'] = str(prefix)
            # Do not override enterprise/user certificate configuration.
            ca = prefix / ('Library/ssl/cacert.pem' if os.name == 'nt' else 'ssl/cacert.pem')
            if ca.is_file():
                env.setdefault('SSL_CERT_FILE', str(ca))
                env.setdefault('REQUESTS_CA_BUNDLE', str(ca))
                if (ca.parent/'certs').is_dir():env.setdefault('SSL_CERT_DIR',str(ca.parent/'certs'))
    return env


def find_conda():
    name = 'Scripts/conda.exe' if os.name == 'nt' else 'bin/conda'
    home = Path.home()
    candidates = [os.environ.get('CONDA_EXE'), shutil.which('conda.exe' if os.name == 'nt' else 'conda')]
    roots = [home/'miniforge3', home/'Miniforge3', home/'miniconda3', home/'anaconda3',
             home/'mambaforge', Path(sys.base_prefix), Path('/opt/homebrew/Caskroom/miniforge/base'),
             Path('/usr/local/Caskroom/miniforge/base'), Path('/opt/conda')]
    if os.name == 'nt':
        for key in ('LOCALAPPDATA', 'ProgramData'):
            if os.environ.get(key):
                roots += [Path(os.environ[key]) / n for n in ('miniforge3', 'Miniforge3', 'miniconda3', 'anaconda3')]
    candidates += [p/name for p in roots]
    for value in candidates:
        if value and Path(value).is_file():
            p = Path(value).absolute()
            # cmd/bat wrappers are deliberately not passed to subprocess.
            if p.suffix.lower() not in ('.bat', '.cmd'):
                return p
    return None


def native_tools(env):
    path = env.get('PATH', '')
    find = lambda name: shutil.which(name, path=path)
    return find('osmium'), next((p for name in ('cabextract','7zz','7z','7za') if (p := find(name))), None), next((p for name in ('c++','g++','clang++') if (p := find(name))), None)


def instructions():
    print('\nInstall Miniforge once from https://github.com/conda-forge/miniforge/releases/latest')
    print('Use your native CPU architecture, then reopen ClioPlay (or run from the Miniforge Prompt).')
    if os.name == 'nt':
        print('For maps also install Visual Studio 2022 Build Tools: https://aka.ms/vs/17/release/vs_BuildTools.exe')
        print('Select Desktop development with C++ (MSVC x64/x86 and Windows 10/11 SDK).')
    elif sys.platform == 'darwin':
        print('For maps run xcode-select --install. Optional system tools: brew install python@3.12 osmium-tool sevenzip')
    else:
        print('For maps install a C++17 compiler. Debian/Ubuntu: sudo apt install build-essential')
        print('Optional system tools: sudo apt install python3 python3-venv osmium-tool cabextract')
    print('For a custom Conda installation set CONDA_EXE to its executable or launch from its activated prompt.')


def ask(message, yes=False):
    print(message, flush=True)
    if yes:
        return True
    if not sys.stdin.isatty():
        return False
    return input('Continue? [y/N] ').strip().lower() in ('y','yes')


def require_approval(message, allow, yes):
    if not allow:
        raise RuntimeError(message + '\nRun the installer with --setup to provision missing dependencies.')
    if not ask(message, yes):
        raise RuntimeError('Dependency setup cancelled; no SD card was changed.')


def check_python(python, env, full):
    code = 'import sys; assert sys.version_info >= (3,11); import psutil'
    if full:
        code += '; import shapely, shapefile, osmium, tzdata; from importlib.metadata import version; '
        code += f'assert all(version(k)==v for k,v in {dict(line.split("==",1) for line in REQUIREMENTS.read_text(encoding="utf-8").splitlines() if line.strip() and not line.startswith("#"))!r}.items())'
    try:
        return run([python,'-c',code],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode == 0
    except (OSError, subprocess.CalledProcessError):
        return False


def sdk_manifest_tool():
    direct = shutil.which('mt.exe')
    if direct:
        return direct
    sdk = Path(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)')) / 'Windows Kits/10/bin'
    candidates = sorted(sdk.glob('*/x64/mt.exe'), reverse=True)
    if not candidates:
        raise RuntimeError('Windows SDK mt.exe missing. Install the Windows SDK via Visual Studio Build Tools, then retry.')
    return str(candidates[0])


def windows_utf8(prefix):
    """Patch only copies in our private Conda environment, never provider caches/system Python.
    The SDK tool reads back the embedded manifest. Replacing a copy avoids mutating
    even an unexpectedly hard-linked package-cache file. Windows 10 1903+ required.
    """
    if os.name != 'nt':
        return
    import xml.etree.ElementTree as ET
    ns1 = 'urn:schemas-microsoft-com:asm.v1'
    ns3 = 'urn:schemas-microsoft-com:asm.v3'
    ns19 = 'http://schemas.microsoft.com/SMI/2019/WindowsSettings'
    ET.register_namespace('', ns1)
    ET.register_namespace('asmv3', ns3)
    mt = sdk_manifest_tool()
    records = {}
    record_path = prefix/'clioplay-windows-utf8.json'
    try:
        previous = json.loads(record_path.read_text(encoding='utf-8'))
    except (OSError, ValueError):
        previous = {}
    with tempfile.TemporaryDirectory(prefix='cp-utf8-', dir=prefix) as t:
        tmp = Path(t)
        for exe in (prefix/'python.exe', prefix/'Library/bin/osmium.exe'):
            if not exe.is_file() or exe.is_symlink():
                raise RuntimeError(f'Missing or redirected local executable: {exe}')
            name = exe.relative_to(prefix).as_posix()
            before = sha(exe)
            if previous.get(name, {}).get('local_sha256') == before:
                records[name] = previous[name]
                continue
            copy = tmp/exe.name
            shutil.copy2(exe,copy)
            manifest = tmp/'original.xml'; modified = tmp/'modified.xml'; verified = tmp/'verified.xml'
            run([mt,'-nologo',f'-inputresource:{copy};#1',f'-out:{manifest}'])
            tree = ET.parse(manifest); root = tree.getroot()
            app = root.find(f'{{{ns3}}}application')
            if app is None: app = ET.SubElement(root,f'{{{ns3}}}application')
            settings = app.find(f'{{{ns3}}}windowsSettings')
            if settings is None: settings = ET.SubElement(app,f'{{{ns3}}}windowsSettings')
            cp = settings.find(f'{{{ns19}}}activeCodePage')
            if cp is None: cp = ET.SubElement(settings,f'{{{ns19}}}activeCodePage')
            if cp.text != 'UTF-8':
                cp.text = 'UTF-8'; tree.write(modified,encoding='utf-8',xml_declaration=True)
                run([mt,'-nologo','-manifest',modified,f'-outputresource:{copy};#1'])
            run([mt,'-nologo',f'-inputresource:{copy};#1',f'-out:{verified}'])
            actual = ET.parse(verified).find(f'.//{{{ns19}}}activeCodePage')
            if actual is None or actual.text != 'UTF-8':
                raise RuntimeError(f'Local UTF-8 manifest verification failed: {exe}')
            os.replace(copy,exe)
            records[name] = {'original_sha256':before,'local_sha256':sha(exe),'activeCodePage':'UTF-8'}
    atomic_json(record_path,records)


def atomic_json(path, value):
    tmp = path.with_suffix(path.suffix+'.tmp')
    tmp.write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
    os.replace(tmp,path)


def windows_helpers(data, env, allow, yes):
    """Build our own C++17 helpers locally with the installed MSVC toolchain."""
    cmake = shutil.which('cmake',path=env['PATH'])
    if not cmake:
        raise RuntimeError('CMake is missing. Run --setup, or install CMake for --system mode.')
    inputs = {name:sha(TOOLS/name) for name in ('desktop_io.h','CMakeLists.txt',*(n+'.cpp' for n in NAMES))}
    key = hashlib.sha256(json.dumps([inputs,platform.machine(),str(cmake),sha(cmake)],sort_keys=True).encode()).hexdigest()[:20]
    directory = data/'native-helpers'/key
    manifest = directory/'manifest.json'
    def valid():
        try:
            obj = json.loads(manifest.read_text(encoding='utf-8'))
            return obj['desktop_io_sha256']==inputs['desktop_io.h'] and all(
                obj['helpers'][n]['source_sha256']==inputs[n+'.cpp'] and
                obj['helpers'][n]['sha256']==sha(directory/(n+'.exe')) for n in NAMES)
        except (OSError,ValueError,KeyError,TypeError):
            return False
    if valid(): return directory
    require_approval('Compile ClioPlay’s two native map helpers locally using Visual Studio C++ Build Tools.',allow,yes)
    directory.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='native-build-',dir=directory.parent) as t:
        stage = Path(t)/'output'; build = Path(t)/'build'
        run([cmake,'-S',TOOLS,'-B',build,'-G','Visual Studio 17 2022','-A','x64'],env=env)
        run([cmake,'--build',build,'--config','Release','--parallel','2'],env=env)
        run([cmake,'--install',build,'--config','Release','--prefix',stage],env=env)
        obj={'desktop_io_sha256':inputs['desktop_io.h'],'helpers':{n:{'file':n+'.exe','sha256':sha(stage/(n+'.exe')),'source_sha256':inputs[n+'.cpp']} for n in NAMES}}
        atomic_json(stage/'manifest.json',obj)
        directory.mkdir(exist_ok=True)
        for n in NAMES: os.replace(stage/(n+'.exe'),directory/(n+'.exe'))
        os.replace(stage/'manifest.json',manifest)
    if not valid(): raise RuntimeError('Local native helper verification failed')
    return directory


def provision(data, full, *, mode='auto', allow=True, yes=False, repair=False):
    """Return (Python executable, environment). Only explicit approved actions install.
    The caller owns the cross-process dependency lock. Map workspaces are separate.
    """
    data = data.resolve()
    if data.is_relative_to(SRC.parent):
        raise RuntimeError('Dependency environments must be outside the ClioPlay source folder.')
    env = clean_env(); current = Path(sys.executable)
    osm, cab, cc = native_tools(env)
    if mode == 'system' or (mode=='auto' and not repair and full and os.name!='nt' and osm and cab and cc and check_python(current,env,True)):
        if repair:raise RuntimeError('--repair is not available with --system; repair your own environment manually.')
        if not check_python(current,env,full) or (full and (not osm or not cab or (os.name!='nt' and not cc))):
            instructions(); raise RuntimeError('System mode requires compatible dependencies already installed; no packages were changed.')
        if full and os.name=='nt':
            env['CLIOPLAY_NATIVE_DIR'] = str(windows_helpers(data,env,allow,yes))
        env['CLIOPLAY_DEPENDENCIES_READY']='1'
        if full:env['CLIOPLAY_HELPER_CACHE']=str(data/'native-cache')
        return current,env
    # The update path needs only psutil, not the map toolchain. Reuse the base
    # interpreter when available, otherwise create a small private venv.
    if not full and not repair and check_python(current,env,False):
        return current,env
    # Choose a stable dependency specification; prefer an existing managed map
    # environment even when the user subsequently installs system tools.
    conda = find_conda()
    use_conda = full and (mode=='managed' or os.name=='nt' or not (osm and cab and cc) or sys.version_info[:2] not in ((3,11),(3,12),(3,13)))
    if mode=='managed' and not full:
        use_conda = bool(conda)
    if full and os.name!='nt' and not cc:
        instructions(); raise RuntimeError('C++17 compiler not found. Install the platform compiler and rerun.')
    if full and sys.platform=='darwin' and subprocess.run(['xcode-select','-p'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode:
        raise RuntimeError('Install Xcode Command Line Tools with xcode-select --install, then retry.')
    specs = [*CONDA_SPECS,*(['cmake'] if os.name=='nt' else [])] if full else ['python=3.12','pip','psutil=7.2.2']
    def environment_key(managed):
        return hashlib.sha256(json.dumps([1,full,managed,platform.machine(),specs,REQUIREMENTS.read_text(encoding='utf-8') if full else CARD_SPEC, None if managed else [str(current),sys.version_info[:2]]]).encode()).hexdigest()[:16]
    group=data/'environments'/('maps' if full else 'update')
    if full and mode=='auto' and (group/environment_key(True)/'clioplay-ready.json').is_file():
        use_conda=True
    key=environment_key(use_conda)
    prefix=group/key
    python = python_at(prefix,use_conda); child = clean_env(prefix,use_conda)
    marker = prefix/'clioplay-ready.json'
    ready = not repair and marker.is_file() and check_python(python,child,full)
    if full and ready:
        o,c,_ = native_tools(child); ready = bool(o and c)
        if os.name=='nt' and use_conda:
            try:
                records=json.loads((prefix/'clioplay-windows-utf8.json').read_text(encoding='utf-8'))
                ready=ready and all(records[n]['local_sha256']==sha(prefix/n) for n in ('python.exe','Library/bin/osmium.exe'))
            except (OSError,ValueError,KeyError): ready=False
    if not ready:
        if use_conda and not conda:
            instructions(); raise RuntimeError('Miniforge/Conda not found. Install it once and rerun, or use system dependencies on macOS/Linux.')
        if full and os.name=='nt' and use_conda: sdk_manifest_tool()
        require_approval(f'Install or repair local {"map-building" if full else "card-discovery"} dependencies in:\n  {prefix}\nDownloads go directly from conda-forge/PyPI to your computer. No global Python packages are changed.' + ('\nWindows: ClioPlay enables UTF-8 in the private copies of Python and Osmium; this changes their local executable manifests, not the system code page.' if full and os.name=='nt' and use_conda else ''),allow,yes)
        prefix.parent.mkdir(parents=True,exist_ok=True)
        if use_conda:
            if prefix.exists() and not (prefix/'conda-meta/history').is_file():
                raise RuntimeError(f'Incomplete environment at {prefix}. Rename that specific folder and rerun; existing maps are unaffected.')
            command='install' if (prefix/'conda-meta/history').is_file() else 'create'
            base = conda.parent if (conda.parent/'conda-meta/history').is_file() else conda.parent.parent
            extra=['--force-reinstall'] if command=='install' else []
            run([conda,command,'--yes','--copy','--override-channels','-c','conda-forge','--strict-channel-priority','--prefix',prefix,*extra,*specs],env=clean_env(base,True))
        elif not python.is_file():
            venv.EnvBuilder(with_pip=True).create(prefix)
        pip_args = [python,'-m','pip','--isolated','install','--only-binary=:all:','--index-url','https://pypi.org/simple']
        if marker.is_file():pip_args.append('--force-reinstall')
        if full: run([*pip_args,'-r',REQUIREMENTS,*([] if use_conda else [CARD_SPEC])],env=child)
        elif not use_conda: run([*pip_args,CARD_SPEC],env=child)
        run([python,'-m','pip','check'],env=child)
        if use_conda and full and os.name=='nt': windows_utf8(prefix)
        if not check_python(python,child,full): raise RuntimeError('Local Python dependencies failed verification.')
        if full:
            o,c,_=native_tools(child)
            if not o or not c: raise RuntimeError('Osmium or CAB extractor is missing from the local environment.')
        atomic_json(marker,{'schema':1,'key':key,'provider':'conda-forge/PyPI' if use_conda else 'system/PyPI'})
    if full and os.name=='nt':
        child['CLIOPLAY_NATIVE_DIR']=str(windows_helpers(data,child,allow,yes))
    child['CLIOPLAY_DEPENDENCIES_READY']='1'
    if full:child['CLIOPLAY_HELPER_CACHE']=str(data/'native-cache')
    return python,child
