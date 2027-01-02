import {DatabaseSync} from 'node:sqlite';
import {readFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {onRequestPost} from '../functions/api/device/activate.js';

const db=new DatabaseSync(':memory:');
db.exec(readFileSync('tools/stats.sql','utf8'));
const env={SPF_STATS:{
 prepare(sql){return {bind:(...values)=>()=>db.prepare(sql).run(...values)}},
 batch(statements){for(const run of statements)run()}
}};
const data={id:'A'.repeat(32),version:'SPF-I v19.0.0',panel:0};
async function send(value,expected){
 const body=JSON.stringify(value);
 const request=new Request('https://test.invalid/api/device/activate',{
  method:'POST',body,headers:{'Content-Type':'application/json','Content-Length':String(body.length)}
 });
 assert.equal((await onRequestPost({request,env})).status,expected);
}
await send({...data,mac:'not allowed'},400);
await send({...data,id:'bad'},400);
await send({...data,panel:5},400);
db.exec("INSERT INTO activity VALUES(1,'expired','old',0)");
await send(data,204);
await send(data,204);
assert.equal(db.prepare("SELECT count(*) AS n FROM activity").get().n,1);
await send({...data,id:'B'.repeat(32)},204);
for(const view of ['daily_active','latest_devices']){
 assert.equal(db.prepare('SELECT devices FROM '+view).get().devices,2);
}
db.close();
console.log('Stats validation, expiry, deduplication and views passed');
