"""NBT Performance Panel | guided, non-destructive first install and disable."""
import argparse
from hashlib import sha256
from io import BytesIO
from pathlib import Path
import re
import secrets
import subprocess
import sys
import xml.etree.ElementTree as ET
from zipfile import ZipFile

from vehicle import require, stationary, gateway

BASE=Path(__file__).resolve().parent/'bundle'
PACKAGE='PerformancePanel.zip'
CHECK='check_most'
SHA={PACKAGE:'a258340777e2e57945464e87d10f284c7be43c7eb205c0c9d3c0927d6ce3cc34',
     CHECK:'7573ad259451b68b0ff6cdc54ea311986cbba939029c1b52e6be01e91dfd0e3a'}
HMI={'libAppFramework.A.so':'3dcbeabc83867bd81cb1d9f27e48f66e936ddb1edecde122da62f8acb7362ccf',
     'libCoreFramework.A.so':'64d8e201052efb0975406d5e29df14d53ce382f98c943112c9c9ca5b2387ff91'}
APP='PerformancePanel'
ROOT='/var/opt/hmi/data/rw'
RO='/opt/hmi/data/ro/Plugins'
RW=ROOT+'/Plugins'
LIVE=RW+'/'+APP
OFF=ROOT+'/PerformancePanel.public-351-1'
EXEC={'panel_values','libPerformancePanel.so'}
FILES=EXEC|{APP+x for x in ('.xml','.manifest','_ALL_Images.zip','_ALL_Texts.zip')}
IDLE='test ! -f /fs/ram3/PerformancePanel-v3.want && test ! -d /fs/ram3/PerformancePanel-v31.run'
RU=False


def tr(en,ru):
    return ru if RU else en


def bundle(folder=BASE):
    data={name:(folder/name).read_bytes() for name in SHA}
    require(all(sha256(data[n]).hexdigest()==v for n,v in SHA.items()),
            tr('Package changed. Download a fresh copy.','Файлы изменены. Скачайте чистую копию.'))
    with ZipFile(BytesIO(data[PACKAGE])) as z:
        require(sorted(z.namelist())==sorted(APP+'/'+n for n in FILES),'Unexpected ZIP contents')
        return {name:z.read(APP+'/'+name) for name in sorted(FILES)},data[CHECK]


def ssh(host):
    require(re.fullmatch('[a-zA-Z0-9][a-zA-Z0-9_.-]{0,127}',host),'Expected an OpenSSH host alias')
    def execute(command,data=b''):
        args=['ssh','-T','-oBatchMode=yes','-oStrictHostKeyChecking=yes',
              '-oClearAllForwardings=yes','-oConnectTimeout=6','-oForwardAgent=no',
              '-oControlPath=none',host,command]
        result=subprocess.run(args,input=data,stdout=subprocess.PIPE,timeout=30)
        require(not result.returncode,'SSH / QNX stopped ('+str(result.returncode)+'): '+command)
        return result.stdout
    return execute


def validate_trial(blob):
    lines=blob.decode('ascii').splitlines()
    expected='4201 4205 4436 4A36 4650 580F 4B23 4B24 4B25 4B30 4B31 4B32'.split()
    require(len(lines)==19 and lines[:2]==['Panel 3.5 MOST DME start','MOST registered']
            and lines[-1]=='MOST trial finished','Incomplete MOST trial')
    for key in expected:
        require(lines.count('DME '+key+' result 2')==1,'Unsupported DME field '+key)
    require(sum(bool(re.fullmatch('4A36 sample [01]',s)) for s in lines)==3,'Invalid 4A36')
    temps=[int(s.split()[2]) for s in lines if re.fullmatch(r'DME 4650 [+-][0-9]{3} C',s)]
    require(len(temps)==1 and -40<=temps[0]<=150,'Invalid 4650')


class Installer:
    def __init__(self,execute,park,package):
        self.run,self.park=execute,park
        self.files,self.probe=package

    def listing(self,path):
        return set(self.run('ls -1a '+path).decode().splitlines())-{'.','..'}

    def kind(self,path,prefix):
        require(self.run('ls -ld '+path).startswith(prefix),'Unexpected file type '+path)

    def exists(self,path):
        parent,name=path.rsplit('/',1)
        return name in self.listing(parent)

    def verify(self,path,partial=False):
        self.kind(path,b'd')
        names=self.listing(path)
        require(names<=FILES and (partial or names==FILES),'Unrecognized panel folder')
        present={}
        for name in sorted(names):
            p=path+'/'+name
            self.kind(p,b'-')
            data=self.run('cat '+p)
            require(data==self.files[name] or (partial and self.files[name].startswith(data)),
                    tr('Different version. Keeping it unchanged.','Установлена другая версия. Замена отменена.'))
            present[name]=data
        return present

    def inspect(self):
        require(self.run('uname -srm').strip()==b'QNX 6.5.0 x86pc','Expected QNX 6.5.0 x86pc')
        for d in (ROOT,RW):
            self.kind(d,b'd')
        active,inactive=self.exists(LIVE),self.exists(OFF)
        require(not (active and inactive),'Both copies exist. Inspect manually.')
        if active:
            self.verify(LIVE)
            return 'active'
        if inactive:
            return 'disabled' if self.verify(OFF,True)==self.files else 'staged'
        return 'absent'

    def compatible(self):
        for name,digest in HMI.items():
            require(sha256(self.run('cat /opt/hmi/lib/'+name)).hexdigest()==digest,
                    'Unsupported HMI revision / Другая версия HMI')
        for d in (RO,RW):
            self.kind(d,b'd')
            names=self.listing(d)
            if d==RO:
                require('TerminalUIApp' in names,'Missing Classic TerminalUIApp')
            for name in sorted(names):
                require(re.fullmatch('[A-Za-z0-9_][A-Za-z0-9_.-]*',name) and name!=APP,
                        'Unexpected plugin entry')
                path=d+'/'+name
                self.kind(path,b'd')
                manifests=[n for n in self.listing(path) if n.endswith(('.manifest','.terminalui'))]
                suffix='.terminalui' if d==RO and name=='TerminalUIApp' else '.manifest'
                require(manifests==[name+suffix],'Unknown plugin manifest layout')
                manifest=path+'/'+manifests[0]
                self.kind(manifest,b'-')
                tree=ET.fromstring(self.run('cat '+manifest))
                ids=tree.findall('.//pluginAppConnector/id')
                require(tree.findtext('name')==name and ids and
                        all(int(item.text)!=216 for item in ids),'Check Etch ID 216 and plugin names')
        entries=self.run('pidin ar | grep HmiMain3D').splitlines()
        ids=[int(row.split()[0]) for row in entries if b'/HmiMain3D ' in row]
        require(len(ids)==1,'Expected one stable HMI process')
        return ids[0]

    def guard(self):
        self.run(IDLE)
        self.park(False)

    def trial(self):
        self.guard()
        tmp='/fs/ram3/PerformancePanel-check-'+secrets.token_hex(8)
        path=tmp+'/'+CHECK
        self.run('mkdir -m 700 '+tmp)
        try:
            self.run('cat > '+path,self.probe)
            require(self.run('cat '+path)==self.probe,'RAM transfer failed')
            self.run('chmod 700 '+path)
            self.guard()
            cmd='cd '+tmp+' && LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib:/boot/lib ./check_most'
            validate_trial(self.run(cmd))
        finally:
            names=self.listing(tmp)
            require(names<={CHECK},'Unexpected RAM contents')
            if CHECK in names:
                self.run('rm '+path)
            require(not self.listing(tmp),'RAM folder busy')
            self.run('rm -R '+tmp)

    def move(self,source,dest):
        self.verify(source)
        require(not self.exists(dest),'Destination exists')
        self.guard()
        self.run('test ! -d '+dest+' && test ! -f '+dest+' && mv '+source+' '+dest)
        require(not self.exists(source),'Source still present')
        self.verify(dest)

    def apply(self,action,confirm):
        state=self.inspect()
        print(tr('Panel on disk','Панель на диске'),'·',state)
        if action=='status' or (action=='disable' and state!='active') or (action=='install' and state=='active'):
            return state
        self.run(IDLE)
        if action=='disable':
            self.park(False)
            confirm(action)
            self.move(LIVE,OFF)
            return 'disabled'
        require(action in ('check','install'),'Unknown action')
        if state=='active':
            return state
        pid=self.compatible()
        self.park(True)
        print(tr('HMI, connector and DME profile match.','HMI, идентификатор и версия DME совпадают.'))
        if action=='check':
            return state
        confirm(action)
        self.park(True)
        print(tr('Testing 12 DME fields in RAM…','Проверка 12 каналов DME через MOST в RAM…'))
        self.trial()
        self.guard()
        if not self.exists(OFF):
            self.run('mkdir -m 755 '+OFF)
        present=self.verify(OFF,True)
        print(tr('Staging and verifying six files…','Копирование и сверка шести файлов…'))
        for name,data in self.files.items():
            path=OFF+'/'+name
            if present.get(name)!=data:
                self.run('cat > '+path,data)
            self.run('chmod '+('755 ' if name in EXEC else '644 ')+path)
        self.verify(OFF)
        require(pid==self.compatible(),'HMI restarted during installation')
        self.move(OFF,LIVE)
        return 'active'


def confirm(action):
    if action=='install':
        print(tr('Run a temporary MOST test and add an auto-start plugin. Incompatible software can cause iDrive restart loops.',
                 'Будет запущен временный тест MOST и добавлен плагин с автозапуском. При несовместимости iDrive может перезапускаться по кругу.'))
    else:
        print(tr('Move the verified plugin out of the active folder.','Проверенная панель будет перемещена из папки активных плагинов.'))
    word=action.upper()
    require(input(tr('Type ','Введите ')+word+tr(' to proceed > ',' для продолжения > ')).strip()==word,
            tr('Cancelled','Отменено'))


def main():
    global RU
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('action',nargs='?',choices=['verify','status','check','install','disable'])
    p.add_argument('--lang',choices=['ru','en'])
    args=p.parse_args()
    print('\nPerformance Panel   /   NBT Classic   ·   3.5.1-public.1\n')
    RU=args.lang=='ru' or (not args.lang and not args.action and input('English [Enter]  /  Русский [1] > ').strip()=='1')
    package=bundle()
    print(tr('Local package verified.','Локальная сборка проверена.'))
    action=args.action
    if not action:
        print(tr('1  Verify offline\n2  Show installed state\n3  Check compatibility\n4  Install or enable\n5  Disable\n0  Exit',
                 '1  Проверить архив офлайн\n2  Состояние установки\n3  Проверить совместимость\n4  Установить или включить\n5  Отключить\n0  Выход'))
        action={'1':'verify','2':'status','3':'check','4':'install','5':'disable'}.get(input('> ').strip())
    if not action or action=='verify':
        return
    print(tr('Park for the entire session. Exit via Back and close other diagnostics. Use one direct ENET connection.',
             'Оставайтесь на стоянке. Закройте панель через Back и остановите другую диагностику. Используйте одно прямое подключение ENET.'))
    require(input(tr('Parked and ready? [y/N] ','Машина на стоянке и готова? [д/Н] ')).strip().lower() in ('y','д'),
            tr('Cancelled','Отменено'))
    remote=ssh(input(tr('Existing SSH alias','Настроенный псевдоним SSH')+' [my-nbt] > ').strip() or 'my-nbt')
    address=None if action=='status' else gateway(input(tr('ENET gateway IPv4 (ZGW)','IPv4 шлюза ENET (ZGW)')+' > ').strip())
    if action!='status':
        print(tr('Checking the selected NBT and gateway…','Проверка выбранных NBT и шлюза…'))
    installer=Installer(remote,lambda full:stationary(address,full),package)
    state=installer.apply(action,confirm)
    print(tr('Final state on disk','Итог на диске'),'·',state)
    if action in ('install','disable'):
        print(tr('No automatic reboot. After a change, restart iDrive while parked.',
                 'Автоперезапуска нет. После изменения перезапустите iDrive на стоянке.'))


if __name__=='__main__':
    try:
        main()
    except (ValueError,OSError,ET.ParseError,subprocess.SubprocessError,EOFError,KeyboardInterrupt) as exc:
        print(tr('Stopped. Check status before retrying.','Остановлено. Перед повтором проверьте состояние.'),str(exc),file=sys.stderr)
        sys.exit(1)
