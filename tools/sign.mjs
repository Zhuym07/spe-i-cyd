// Offline SPF-I release signing. Keep the private key outside the checkout.
import fs from 'node:fs';
import crypto from 'node:crypto';
import path from 'node:path';
const cmd=process.argv[2], priv=process.env.SPF_SIGNING_KEY;
const pub='release/public.pem', dest='release/SPFI.UPD';
const hash=data=>crypto.createHash('sha256').update(data).digest();
const revision=190000, version='19.0.0';
if(cmd==='init'||cmd==='sign'){
 if(!priv||!path.relative(process.cwd(),path.resolve(priv)).startsWith('..'+path.sep))throw Error('Set SPF_SIGNING_KEY outside this checkout');
}
if(cmd==='init'){
 if(fs.existsSync(pub))throw Error('Existing release public key');
 const k=crypto.generateKeyPairSync('ec',{namedCurve:'prime256v1'});
 fs.writeFileSync(priv,k.privateKey.export({format:'pem',type:'pkcs8'}),{flag:'wx',mode:0o600});
 fs.writeFileSync(pub,k.publicKey.export({format:'pem',type:'spki'}));
 const bytes=k.publicKey.export({format:'der',type:'spki'});
 fs.writeFileSync('rescue/src/key.h','static const unsigned char pubKey[]={'+Array.from(bytes).join(',')+'};\n');
}else{
 const key=fs.readFileSync(pub);
 const der=crypto.createPublicKey(key).export({format:'der',type:'spki'});
 if(!fs.readFileSync('rescue/src/key.h','utf8').includes(Array.from(der).join(',')))throw Error('Recovery key mismatch');
 const verify=b=>b.length>1136&&b.length<=112+0x2a0000&&b.subarray(0,8).equals(Buffer.from('SPFIOTA1'))&&b.readUInt32LE(8)===revision&&b.readUInt32LE(12)===b.length-112&&b[112]===233&&b.subarray(112).includes(Buffer.from('SPF-I v'+version))&&crypto.verify('sha256',b.subarray(0,48),{key,dsaEncoding:'ieee-p1363'},b.subarray(48,112))&&hash(b.subarray(112)).equals(b.subarray(16,48));
 if(cmd==='sign'){
  const app=fs.readFileSync('firmware/.pio/build/cyd/firmware.bin'),header=Buffer.alloc(48);
  header.write('SPFIOTA1');header.writeUInt32LE(revision,8);header.writeUInt32LE(app.length,12);hash(app).copy(header,16);
  const sig=crypto.sign('sha256',header,{key:fs.readFileSync(priv),dsaEncoding:'ieee-p1363'});
  const image=Buffer.concat([header,sig,app]);
  if(!verify(image))throw Error('Wrong key, version or size');
  fs.writeFileSync(dest,image);
 }else if(cmd!=='verify')throw Error('Expected init, sign or verify');
 const image=fs.readFileSync(dest);
 if(!verify(image))throw Error('Invalid package');
 for(const i of [0,8,12,16,48,80,112,2048,image.length-1]){
  const x=Buffer.from(image);x[i]^=1;
  if(verify(x))throw Error('Bad package accepted');
 }
 console.log('Verified SPF-I '+version+' signed OTA image');
}
