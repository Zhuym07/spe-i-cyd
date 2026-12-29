import {mkdir,copyFile} from 'node:fs/promises';
await mkdir('site/licenses',{recursive:true});
for(const [key,name] of Object.entries({'@espressif/esptool-js':'LICENSE','pako':'LICENSE','esp-flasher-stub':'LICENSE-APACHE','atob-lite':'LICENSE.md'})){
 await copyFile('node_modules/'+key+'/'+name,'site/licenses/'+key.split('/').pop()+'.txt');
}
await copyFile('firmware/FONT_LICENSE.txt','site/licenses/font.txt');
await copyFile('LICENSE','site/licenses/GPL-3.0.txt');
