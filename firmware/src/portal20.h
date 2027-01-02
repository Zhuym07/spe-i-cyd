#pragma once


// Only run on the temporary, password-protected chat AP.
namespace Portal {
static DNSServer dns;
static bool listening=false;
static bool local(){
 const String host=server.hostHeader();
 return host=="192.168.4.1"||host=="192.168.4.1:80";
}
static void redirect(){
 server.sendHeader("Cache-Control","no-store");
 if(server.method()!=HTTP_GET&&server.method()!=HTTP_HEAD){
  server.send(404,"text/plain","Not found");return;
 }
 if(local()&&server.uri()=="/favicon.ico"){
  server.send(204,"text/plain","");return;
 }
 // Never reflect a probe's host, path, or query into the redirect.
 server.sendHeader("Location","http://192.168.4.1/",true);
 server.send(302,"text/plain","Open http://192.168.4.1/");
}
static void start(){
 dns.setTTL(0);
 listening=dns.start(53,"*",WiFi.softAPIP());
 server.onNotFound(redirect);
 if(!listening)Serial.println("Portal DNS unavailable, use 192.168.4.1");
}
static void stop(){
 if(listening)dns.stop();
 listening=false;
}
static void tick(){if(listening)dns.processNextRequest();}
}
