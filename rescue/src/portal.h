#pragma once
#include <DNSServer.h>

// Only run on the temporary, password-protected recovery AP.
namespace Portal {
static DNSServer dns;
static bool listening=false;
static bool local(){
 const String host=web.hostHeader();
 return host=="192.168.4.1"||host=="192.168.4.1:80";
}
static void redirect(){
 web.sendHeader("Cache-Control","no-store");
 if(web.method()!=HTTP_GET&&web.method()!=HTTP_HEAD){
  web.send(404,"text/plain","Not found");return;
 }
 if(local()&&web.uri()=="/favicon.ico"){
  web.send(204,"text/plain","");return;
 }
 // Never reflect a probe's host, path, or query into the redirect.
 web.sendHeader("Location","http://192.168.4.1/",true);
 web.send(302,"text/plain","Open http://192.168.4.1/");
}
static void start(){
 dns.setTTL(0);
 listening=dns.start(53,"*",WiFi.softAPIP());
 web.onNotFound(redirect);
 if(!listening)Serial.println("Portal DNS unavailable, use 192.168.4.1");
}
static void stop(){
 if(listening)dns.stop();
 listening=false;
}
static void tick(){if(listening)dns.processNextRequest();}
}
