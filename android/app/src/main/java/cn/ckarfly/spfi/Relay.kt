// SPDX-License-Identifier: GPL-3.0-only
@file:Suppress("MissingPermission")
package cn.ckarfly.spfi

import android.app.*
import android.bluetooth.*
import android.content.*
import android.service.notification.*
import java.util.UUID
import java.util.concurrent.ArrayBlockingQueue
import java.util.concurrent.TimeUnit
import kotlinx.coroutines.flow.MutableStateFlow

val Context.prefs get()=getSharedPreferences("relay",Context.MODE_PRIVATE)
object Link {
 val status=MutableStateFlow(R.string.offline)
 val running=MutableStateFlow(false)
 @Volatile var ready=false
 val lines=ArrayBlockingQueue<String>(8)
 fun send(value:String){
  if(!ready)return
  val stamp=java.time.LocalTime.now().format(java.time.format.DateTimeFormatter.ofPattern("HH:mm",java.util.Locale.ROOT))
  val s=lineForDevice("[$stamp] $value")
  if(s.length>8&&!lines.offer(s)){lines.poll();lines.offer(s)}
 }
}

class Listener:NotificationListenerService(){
 private val seen=linkedMapOf<String,Int>()
 override fun onNotificationRemoved(sbn:StatusBarNotification){seen.remove(sbn.key)}
 override fun onNotificationPosted(sbn:StatusBarNotification){
  val pkg=sbn.packageName
  val n=sbn.notification
  if(!Link.ready || pkg==packageName || !prefs.getBoolean("allow:$pkg",false) ||
    sbn.isOngoing || n.flags and Notification.FLAG_GROUP_SUMMARY!=0 ||
    n.visibility==Notification.VISIBILITY_SECRET || n.category==Notification.CATEGORY_PROGRESS)return
  val label=runCatching{packageManager.getApplicationLabel(packageManager.getApplicationInfo(pkg,0)).toString()}.getOrDefault(pkg)
  val title=n.extras.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
  val body=(n.extras.getCharSequence(Notification.EXTRA_BIG_TEXT)?:n.extras.getCharSequence(Notification.EXTRA_TEXT))?.toString().orEmpty()
  val text="$title $body"
  val hash=text.hashCode()
  if(seen.put(sbn.key,hash)==hash)return
  if(seen.size>96)seen.remove(seen.keys.first())
  val privateMode=!prefs.getBoolean("content",false)||getSystemService(KeyguardManager::class.java).isDeviceLocked||
    Regex("验证码|动态码|口令|OTP|verification|[0-9]{4,8}",RegexOption.IGNORE_CASE).containsMatchIn(text)
  Link.send(if(privateMode)"$label  ·  "+localized().getString(R.string.private_message) else "$label / $title  $body")
 }
}

class Relay:Service(){
 override fun onBind(i:Intent?)=null
 @Volatile var alive=true
 @Volatile var socket:BluetoothSocket?=null
 private var worker:Thread?=null
 override fun onStartCommand(i:Intent?,flags:Int,id:Int):Int {
  if(worker!=null)return START_NOT_STICKY
  val addr=prefs.getString("mac",null)?:run{stopSelf();return START_NOT_STICKY}
  prefs.registerOnSharedPreferenceChangeListener(languageChange)
  showService()
  Link.running.value=true
  worker=Thread{
   while(alive){
    try{
     Link.status.value=R.string.connecting
     val device=getSystemService(BluetoothManager::class.java).adapter.getRemoteDevice(addr)
     val s=device.createRfcommSocketToServiceRecord(UUID.fromString("00001101-0000-1000-8000-00805f9b34fb"))
     socket=s
     if(!alive)break
     val watchdog=Runnable{runCatching{s.close()}}
     mainExecutorCompat.postDelayed(watchdog,20000)
     try {
      s.connect()
      for(b in "SPFI-LINK/1\n".toByteArray())check(s.inputStream.read()==b.toInt())
     }finally{mainExecutorCompat.removeCallbacks(watchdog)}
     if(!alive)break
     Link.ready=true;Link.status.value=R.string.online
     while(alive){
      val line=Link.lines.poll(8,TimeUnit.SECONDS).orEmpty()
      if(alive)s.outputStream.write((line+"\n").toByteArray())
     }
    }catch(_:Exception){if(alive)Link.status.value=R.string.retrying}
    finally{
     if(alive){Link.ready=false;Link.lines.clear()}
     runCatching{socket?.close()}
    }
    if(alive)try{Thread.sleep(5000)}catch(_:InterruptedException){break}
   }
  }.also{it.start()}
  return START_NOT_STICKY
 }
 private val mainExecutorCompat=android.os.Handler(android.os.Looper.getMainLooper())
 private val languageChange=android.content.SharedPreferences.OnSharedPreferenceChangeListener{_,key->
  if(key=="uiLanguage"&&alive&&worker!=null)showService()
 }
 override fun onConfigurationChanged(newConfig:android.content.res.Configuration){
  super.onConfigurationChanged(newConfig)
  if(alive&&worker!=null)showService()
 }
 private fun showService(){
  val ctx=localized()
  val nm=getSystemService(NotificationManager::class.java)
  nm.createNotificationChannel(NotificationChannel("link",ctx.getString(R.string.channel),NotificationManager.IMPORTANCE_LOW))
  val open=PendingIntent.getActivity(this,0,Intent(this,MainActivity::class.java),PendingIntent.FLAG_IMMUTABLE)
  startForeground(42,Notification.Builder(this,"link").setSmallIcon(android.R.drawable.stat_sys_data_bluetooth)
   .setContentTitle(ctx.getString(R.string.app_name)).setContentText(ctx.getString(R.string.service)).setContentIntent(open).setOngoing(true).build())
 }
 override fun onDestroy(){
  prefs.unregisterOnSharedPreferenceChangeListener(languageChange)
  alive=false;Link.ready=false;Link.lines.clear()
  worker?.interrupt();runCatching{socket?.close()}
  Link.status.value=R.string.offline;Link.running.value=false
  super.onDestroy()
 }
}
