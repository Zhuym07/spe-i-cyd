"""Build SPF-I's optional card font from 8x16 / 16x16 Unicode .hex.gz data."""
from pathlib import Path
import gzip, hashlib, struct, sys

def build(source, notice):
    # Header sector, 17 plane directories of 256 little-endian page IDs each.
    blob = bytearray(512) + bytearray(b'\xff' * (17 * 512))
    pages = {}
    count = 0
    with gzip.open(source, 'rt', encoding='ascii') as lines:
        for line in lines:
            code, raw = line.strip().split(':')
            cp, bits = int(code,16), bytes.fromhex(raw)
            if not 0 <= cp <= 0x10ffff or 0xd800 <= cp <= 0xdfff:
                raise ValueError(code)
            if len(bits)==16:
                shift = 8 if cp<128 else 4
                bits = b''.join((b<<shift).to_bytes(2,'big') for b in bits)
            if len(bits)!=32:
                raise ValueError(code)
            page = cp>>8
            if page not in pages:
                struct.pack_into('<H',blob,512+2*page,len(pages))
                pages[page] = len(blob)
                blob.extend(bytes(256*34))
            offset = pages[page]+34*(cp&255)
            if any(blob[offset:offset+34]):
                raise ValueError('duplicate '+code)
            check = 0x811c
            for b in bits:
                check = ((check ^ b)*257)&65535
            struct.pack_into('<32sH',blob,offset,bits,check)
            count += 1
    blob.extend(notice)
    struct.pack_into('<8sIII',blob,0,b'SPFIFNT1',len(pages),len(blob),count)
    return blob

if __name__=='__main__':
    dest=Path('site/fonts/Unicode.bin')
    data=build(sys.argv[1],dest.with_name('OFL.txt').read_bytes())
    dest.write_bytes(data)
    print(len(data),hashlib.sha256(data).hexdigest())
