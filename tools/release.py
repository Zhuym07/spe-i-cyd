from pathlib import Path
import os,subprocess,struct,sys,re,json,base64
from hashlib import md5,sha256
root=Path(__file__).resolve().parents[1]
os.chdir(root)
release=Path('release')
out=Path('site/firmware')
out.mkdir(exist_ok=True,parents=True)
subprocess.run(['node','tools/sign.mjs','verify'],check=True)
upd=(release/'SPFI.UPD').read_bytes()
app=upd[112:]
rec=(release/'recovery.bin').read_bytes()
boot=(release/'bootloader.bin').read_bytes()
part=(release/'partitions.bin').read_bytes()
init=(release/'boot_app0.bin').read_bytes()
assert len(part)==3072 and len(init)==8192 and len(app)<=0x2a0000 and len(boot)<=0x7000 and len(rec)<=0x108000
assert base64.b64decode(''.join((release/'public.pem').read_text().splitlines()[1:-1])) in rec
assert Path('rescue/lab.csv').read_text()==Path('firmware/ota.csv').read_text()
assert b'SPFI slot=' in boot and b'REC19 serial ready' in rec
for data in (boot,rec,app):
 assert data[0]==233 and data[23]==1 and sha256(data[:-32]).digest()==data[-32:]
 assert not re.search(rb'(?i)([a-z]:[/\\]users[/\\]|/home/[^/]+/|/Users/[^/]+/)',data)
for i,expected in enumerate([(1,2,0x9000,0x5000),(1,0,0xe000,0x2000),(0,16,65536,0x2a0000),(0,17,0x2b0000,0x108000),(1,64,0x3b8000,0x38000),(1,3,0x3f0000,65536)]):
 assert struct.unpack_from('<BBII',part,i*32+2)==expected
blob=bytearray(b'\xff'*(0x2b0000+len(rec)))
for pos,payload in [(4096,boot),(32768,part),(57344,init),(65536,app),(0x2b0000,rec)]:
 blob[pos:pos+len(payload)]=payload
assert blob[0x10000:0x10000+len(app)]==app
full=out/'spf-i-v19.bin'
full.write_bytes(blob)
(out/'SPFI.UPD').write_bytes(upd)
subprocess.run([sys.executable,'firmware/check_about.py',str(full)],check=True)
info=dict(version='19.1.1',size=len(blob),sha256=sha256(blob).hexdigest(),partition=md5(part).hexdigest(),app=md5(app).hexdigest(),appSize=len(app),full=md5(blob).hexdigest(),head=md5(blob[:0x9000]).hexdigest(),tail=md5(blob[0xe000:]).hexdigest(),recovery=md5(rec).hexdigest(),otaSha256=sha256(upd).hexdigest())
(out/'v19.json').write_text(json.dumps(info,indent=2)+'\n')
(out/'SHA256SUMS').write_text(info['sha256']+'  '+full.name+'\n'+info['otaSha256']+'  SPFI.UPD\n')
print(info)
