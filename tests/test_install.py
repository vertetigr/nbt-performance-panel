"""Rehearse the public ZIP against an in-memory head unit and synthetic DME."""
import io
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch, Mock

import install as i
import vehicle as v

DIDS='4201 4205 4436 4A36 4650 580F 4B23 4B24 4B25 4B30 4B31 4B32'.split()
LOG=('Panel 3.5 MOST DME start\nMOST registered\n'+
     ''.join(f'DME {k} result 2\n' for k in DIDS)+'4A36 sample 0\n'*3+
     'DME 4650 +040 C\nMOST trial finished\n').encode()


class QNX:
    def __init__(self):
        self.fs={i.ROOT:None,i.RO:None,i.RW:None}
        self.plugin(i.RO,'TerminalUIApp',140,'.terminalui')
        self.plugin(i.RW,'Example',211)
        self.ops=[]
        self.pid=77
        self.busy=False
        self.log=LOG
        self.cut=False

    def plugin(self,d,name,number,ext='.manifest'):
        path=d+'/'+name
        self.fs[path]=None
        self.fs[path+'/'+name+ext]=(
            f'<plugin><name>{name}</name><config><dependencies><pluginAppConnector>'
            f'<id>{number}</id></pluginAppConnector></dependencies></config></plugin>').encode()

    def __call__(self,cmd,data=b''):
        self.ops.append(cmd)
        if cmd==i.IDLE:
            v.require(not self.busy,'busy')
            return b''
        if cmd=='uname -srm':return b'QNX 6.5.0 x86pc'
        if cmd.startswith('pidin '):return f'{self.pid} /opt/hmi/bin/HmiMain3D app'.encode()
        if cmd.startswith('cat /opt/hmi/lib/'):return b'test'
        if cmd.startswith('cd '):
            assert self.fs[cmd.split()[1]+'/check_most']==i.bundle()[1]
            return self.log
        path=cmd.split()[-1]
        if cmd.startswith('ls -ld '):return b'd' if self.fs[path] is None else b'-'
        if cmd.startswith('ls -1a '):
            assert path in self.fs
            return '\n'.join(k.rsplit('/',1)[1] for k in self.fs if k.rsplit('/',1)[0]==path).encode()
        if cmd.startswith('cat > '):
            if self.cut and path==i.OFF+'/PerformancePanel_ALL_Images.zip':
                self.fs[path]=data[:31]
                raise ConnectionError('transfer')
            self.fs[path]=data
        elif cmd.startswith('cat '):return self.fs[path]
        elif cmd.startswith('mkdir '):
            assert path not in self.fs
            self.fs[path]=None
        elif cmd.startswith('test ! -d '):
            source=cmd.split()[-2]
            assert path not in self.fs and source in self.fs
            for key in list(self.fs):
                if key==source or key.startswith(source+'/'):
                    self.fs[path+key[len(source):]]=self.fs.pop(key)
        elif cmd.startswith('chmod '):assert path in self.fs
        elif cmd.startswith('rm '):
            assert path.startswith('/fs/ram3/PerformancePanel-check-')
            del self.fs[path]
        else:raise AssertionError(cmd)
        return b''


class Install(unittest.TestCase):
    def setUp(self):
        self.host=QNX()
        self.original=self.host.fs.copy()
        self.park=Mock()
        self.confirm=Mock()
        self.inst=i.Installer(self.host,self.park,i.bundle())
        self.enterContext(patch.object(i,'HMI',{k:i.sha256(b'test').hexdigest() for k in i.HMI}))
        self.enterContext(patch('sys.stdout',io.StringIO()))

    def apply(self,action):
        return self.inst.apply(action,self.confirm)

    def tearDown(self):
        for k,b in self.original.items():
            self.assertEqual(self.host.fs[k],b)
        self.assertFalse(any(k.startswith('/fs/ram3') for k in self.host.fs))

    def test_roundtrip(self):
        for action,state in [('install','active'),('install','active'),('status','active'),
                             ('disable','disabled'),('disable','disabled'),('install','active')]:
            self.assertEqual(self.apply(action),state)
        self.assertEqual(self.confirm.call_count,3)
        self.assertEqual(self.inst.verify(i.LIVE),self.inst.files)

    def test_read_only(self):
        self.assertEqual(self.apply('status'),'absent')
        self.park.assert_not_called()
        self.assertEqual(self.apply('check'),'absent')
        self.assertTrue(all(c.startswith(('ls ','cat /','test ','pidin ','uname ')) for c in self.host.ops))
        self.assertEqual(self.original,self.host.fs)

    def test_unknown_panel(self):
        self.host.plugin(i.RW,i.APP,216)
        for action in ('install','disable'):
            with self.assertRaises(ValueError):self.apply(action)
        self.confirm.assert_not_called()

    def test_reentry(self):
        self.host.cut=True
        with self.assertRaises(ConnectionError):self.apply('install')
        self.assertEqual(self.apply('status'),'staged')
        self.host.cut=False
        self.assertEqual(self.apply('install'),'active')

    def test_collision(self):
        self.host.plugin(i.RW,'Other',216)
        with self.assertRaises(ValueError):self.apply('install')
        self.assertNotIn(i.OFF,self.host.fs)

    def test_busy(self):
        self.host.busy=True
        with self.assertRaises(ValueError):self.apply('install')
        self.confirm.assert_not_called()

    def test_cancel(self):
        self.confirm.side_effect=ValueError('cancel')
        with self.assertRaises(ValueError):self.apply('install')
        self.assertEqual(self.host.fs,self.original)

    def test_moving_before_move(self):
        def parked(full):
            if i.OFF in self.host.fs:raise ValueError('moving')
        self.park.side_effect=parked
        with self.assertRaises(ValueError):self.apply('install')
        self.assertNotIn(i.LIVE,self.host.fs)

    def test_failed_most(self):
        self.host.log=LOG.replace(b'4A36 sample 0',b'4A36 sample 2')
        with self.assertRaises(ValueError):self.apply('install')
        self.assertEqual(self.original,self.host.fs)

    def test_bad_library(self):
        with patch.object(i,'HMI',{'bad':'unknown'}),self.assertRaises(ValueError):self.apply('install')
        self.assertEqual(self.original,self.host.fs)

    def test_changed_package(self):
        with tempfile.TemporaryDirectory() as d:
            for n in i.SHA:(Path(d)/n).write_bytes((i.BASE/n).read_bytes()+b'x')
            with self.assertRaises(ValueError):i.bundle(Path(d))

    def test_bad_alias(self):
        for name in ['-x','h x','h;foo','user@host','']:
            with self.assertRaises(ValueError):i.ssh(name)


class Vehicle(unittest.TestCase):
    def test_profile(self):
        svk=bytes.fromhex('01010002')+bytes(13)+b''.join(b'\x08'+x for x in v.PROFILE)
        good=[b'\0',svk,bytes.fromhex('10000000'),b'\1'+v.CALID.ljust(16),b'\0']
        reader=Mock(side_effect=good)
        v.check(reader)
        self.assertEqual([c.args[0] for c in reader.call_args_list],['010D','22F101','0900','0904','010D'])
        for index,value in enumerate([b'\1',svk[:-1],bytes(4),b'\1'+b'other'.ljust(16),b'\2']):
            reader=Mock(side_effect=good[:index]+[value])
            with self.assertRaises(ValueError):v.check(reader)
            self.assertEqual(reader.call_count,index+1)

    def test_fixed_reads(self):
        s=Mock()
        with self.assertRaises(ValueError):v.read(s,'220000')
        s.sendall.assert_not_called()
        s.recv.side_effect=[struct.pack('>IH',5,1),bytes.fromhex('12f4410d00')]
        self.assertEqual(v.read(s,'010D'),bytes(1))
        s.sendall.assert_called_once_with(bytes.fromhex('000000040001f412010d'))

    def test_address(self):
        self.assertEqual(v.gateway('169.254.1.20'),'169.254.1.20')
        for address in ['invalid','127.0.0.1','169.254.1.255','192.168.10.1']:
            with self.assertRaises(ValueError):v.gateway(address)
