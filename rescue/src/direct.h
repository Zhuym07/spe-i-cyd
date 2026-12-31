// No card: accept the signed header first. Re-read flash before changing otadata.
static bool online=false,alreadyCurrent=false;
static Header hdr;
static esp_ota_handle_t directHandle;
static bool writing;
static void abortStream(){
 if(writing)esp_ota_abort(directHandle);
 writing=false;
}
static bool chunk(uint8_t* buf,size_t n){
 if(received<sizeof hdr){
  size_t k=min(sizeof hdr-received,n);
  memcpy((uint8_t*)&hdr+received,buf,k);received+=k;buf+=k;n-=k;
  if(received<sizeof hdr)return true;
  if(!valid(hdr))return false;
  if(online&&hdr.rev<=pref.getUInt("rev",190000)&&!pref.getUChar("pending",0)){
   esp_ota_img_states_t state;
   if(esp_ota_get_state_partition(target,&state)==ESP_OK&&state==ESP_OTA_IMG_VALID){
    alreadyCurrent=true;return false;
   }
  }
  if(!pref.putUChar("pending",3)||esp_ota_begin(target,hdr.len,&directHandle)!=ESP_OK)return false;
  writing=true;show("WRITING APP",0);
 }
 if(n>hdr.len-(received-sizeof hdr)||(n&&esp_ota_write(directHandle,buf,n)!=ESP_OK))return false;
 unsigned prev=(received-sizeof hdr)*20/hdr.len;received+=n;
 unsigned now=(received-sizeof hdr)*20/hdr.len;
 if(now!=prev)show("WRITING APP",now*5);
 return true;
}
static bool finishStream(){
 if(!writing||received!=sizeof hdr+hdr.len)return false;
 writing=false;
 if(esp_ota_end(directHandle)!=ESP_OK)return false;
 mbedtls_sha256_context c;mbedtls_sha256_init(&c);
 bool ok=!mbedtls_sha256_starts_ret(&c,0);
 for(unsigned pos=0;ok&&pos<hdr.len;){
  unsigned n=min((unsigned)sizeof block,hdr.len-pos);
  ok=esp_partition_read(target,pos,block,n)==ESP_OK&&!mbedtls_sha256_update_ret(&c,block,n);
  pos+=n;delay(1);
 }
 uint8_t sum[32];ok=ok&&!mbedtls_sha256_finish_ret(&c,sum)&&!memcmp(sum,hdr.digest,32);
 mbedtls_sha256_free(&c);
 if(!ok||!pref.putUInt("rev",hdr.rev)||!bootApp())return false;
 pref.putUChar("pending",0);return true;
}
static void receiveDirect(){
 auto& u=web.upload();
 if(u.status==UPLOAD_FILE_START){
  abortStream();received=0;transfer=!reboot;ready=false;
 }else if(u.status==UPLOAD_FILE_WRITE&&transfer){
  transfer=chunk(u.buf,u.currentSize);
  if(!transfer)abortStream();
 }else if(u.status==UPLOAD_FILE_END||u.status==UPLOAD_FILE_ABORTED){
  bool ok=transfer&&u.status==UPLOAD_FILE_END&&u.totalSize==received&&finishStream();
  abortStream();transfer=false;
  info=ok?"Verified. Restarting.":"Rejected. Upload a complete signed package.";
  show(ok?"RESTARTING":"UPLOAD AGAIN",ok?100:-1);
 }
}
