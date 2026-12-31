"""Run after PlatformIO. Produce only the application and the full factory image."""
from pathlib import Path
from hashlib import md5,sha256
import json,os,subprocess,sys,re
root=Path(__file__).resolve().parents[1]
b=root/'firmware/.pio/build/cyd'
# Recheck prebuilt artifacts when packaging without a PlatformIO build.
subprocess.run([sys.executable,str(root/'firmware/check_about.py'),str(b/'firmware.bin')],check=True)
out=root/'site/firmware'
out.mkdir(exist_ok=True,parents=True)
pkg=Path(os.environ.get('PLATFORMIO_CORE_DIR',Path.home()/'.platformio'))/'packages'
tool=pkg/'tool-esptoolpy/esptool.py'
boot=pkg/'framework-arduinoespressif32/tools/partitions/boot_app0.bin'
full=out/'spf-i-v18-beta.bin'
app=b/'firmware.bin'
subprocess.run([sys.executable,str(tool),'--chip','esp32','merge_bin','-o',str(full),'--flash_mode','dio','--flash_freq','40m','--flash_size','4MB','0x1000',str(b/'bootloader.bin'),'0x8000',str(b/'partitions.bin'),'0xe000',str(boot),'0x10000',str(app)],check=True)
blob=full.read_bytes()
assert blob[65536:]==app.read_bytes() and len(blob)<=0x310000 and b'SPF-I v18-beta' in blob
assert not re.search(rb'(?i)([a-z]:[/\\]users[/\\]|/home/[^/]+/|/Users/[^/]+/)',blob)
info=dict(version='18.0.0-beta',size=len(blob),sha256=sha256(blob).hexdigest(),partition=md5(blob[32768:35840]).hexdigest(),app=md5(blob[65536:]).hexdigest(),full=md5(blob).hexdigest())
(out/'v18-beta.json').write_text(json.dumps(info,indent=2)+'\n')
(out/'SHA256SUMS').write_text(info['sha256']+'  '+full.name+'\n')
print(info)
