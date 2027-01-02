// SPDX-License-Identifier: GPL-3.0-only
@file:Suppress("MissingPermission")
package cn.ckarfly.spfi

import android.Manifest
import android.app.NotificationManager
import android.bluetooth.*
import android.content.*
import android.content.pm.PackageManager
import android.os.*
import android.provider.Settings
import androidx.activity.ComponentActivity
import androidx.activity.compose.*
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.*
import kotlinx.coroutines.*

private fun suffix(addr:String)=addr.replace(":","").takeLast(4).uppercase(java.util.Locale.ROOT)
private fun linkName(addr:String)="SPF-I Link "+suffix(addr)
private fun matchesLink(name:String?,addr:String)=name.equals("SPF-I Link",true)||name.equals(linkName(addr),true)

class MainActivity:ComponentActivity(){
 private val adapter get()=getSystemService(BluetoothManager::class.java).adapter
 private val found=mutableStateMapOf<String,String>()
 private var scanning by mutableStateOf(false)
 private var hint by mutableStateOf("")
 private var pairing by mutableStateOf("")
 private val timer=Handler(Looper.getMainLooper())
 private val timeout=Runnable{stopScan()}
 private val scanPermission=registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()){
  if(it.values.all{ok->ok}&&it.isNotEmpty())scan() else hint=getString(R.string.scan_permission)
 }
 private fun stopScan(){
  timer.removeCallbacks(timeout)
  if(scanning)runCatching{adapter.cancelDiscovery()}
  scanning=false
 }
 private fun scan(){
  val needed=if(Build.VERSION.SDK_INT>=31)arrayOf(Manifest.permission.BLUETOOTH_SCAN,Manifest.permission.BLUETOOTH_CONNECT) else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
  if(needed.any{checkSelfPermission(it)!=PackageManager.PERMISSION_GRANTED}){scanPermission.launch(needed);return}
  found.clear()
  hint=""
  scanning=runCatching{adapter.isEnabled&&adapter.startDiscovery()}.getOrDefault(false)
  if(scanning)timer.postDelayed(timeout,22000)
  else hint=getString(R.string.scan_failed)
 }
 private val events=object:BroadcastReceiver(){
  override fun onReceive(c:Context,i:Intent){
   runCatching{
    if(i.action==BluetoothAdapter.ACTION_DISCOVERY_FINISHED){
     if(scanning&&found.isEmpty())hint=getString(R.string.not_found)
     scanning=false;timer.removeCallbacks(timeout);return
    }
    val d=i.getParcelableExtra<BluetoothDevice>(BluetoothDevice.EXTRA_DEVICE)?:return
    val addr=d.address
    if(i.action==BluetoothDevice.ACTION_BOND_STATE_CHANGED){
     refresh++
     if(addr==pairing&&d.bondState!=BluetoothDevice.BOND_BONDING){
      pairing=""
      if(d.bondState==BluetoothDevice.BOND_BONDED){found.remove(addr);hint=getString(R.string.paired)}
      else hint=getString(R.string.pair_failed)
     }
    }else if(scanning&&d.bondState==BluetoothDevice.BOND_NONE){
     val name=d.name?:i.getStringExtra(BluetoothDevice.EXTRA_NAME).orEmpty()
     if(name.startsWith("SPF-I",true)||d.type==BluetoothDevice.DEVICE_TYPE_CLASSIC||d.type==BluetoothDevice.DEVICE_TYPE_DUAL)
      found[addr]=if(matchesLink(name,addr))linkName(addr) else name.ifBlank{getString(R.string.unknown_device)}
    }
   }
  }
 }
 override fun onStart(){
  super.onStart()
  androidx.core.content.ContextCompat.registerReceiver(this,events,IntentFilter().apply{
   addAction(BluetoothDevice.ACTION_FOUND);addAction(BluetoothDevice.ACTION_NAME_CHANGED)
   addAction(BluetoothDevice.ACTION_BOND_STATE_CHANGED);addAction(BluetoothAdapter.ACTION_DISCOVERY_FINISHED)
  },androidx.core.content.ContextCompat.RECEIVER_EXPORTED)
 }
 override fun onStop(){stopScan();unregisterReceiver(events);super.onStop()}
 private var refresh by mutableIntStateOf(0)
 private val permissions=registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()){refresh++}
 override fun onResume(){super.onResume();refresh++
  if(pairing.isNotEmpty()&&runCatching{adapter.getRemoteDevice(pairing).bondState!=BluetoothDevice.BOND_BONDING}.getOrDefault(true)){pairing="";hint=""}}
 override fun attachBaseContext(base:Context){super.attachBaseContext(base.localized())}
 @Composable private fun LanguageMenu(){
  var open by remember{mutableStateOf(false)}
  Box{
   TextButton({open=true}){Text(if(resources.configuration.locales[0].language=="zh")"中 / EN" else "EN / 中")}
   DropdownMenu(expanded=open,onDismissRequest={open=false}){
    val current=languageTag()
    for((tag,label) in listOf("" to getString(R.string.system),"zh-CN" to "简体中文","en" to "English")){
     DropdownMenuItem(text={Text(label)},trailingIcon={if(current==tag)Text("✓")},onClick={
      open=false
      if(tag!=current){
       if(Build.VERSION.SDK_INT>=33)getSystemService(android.app.LocaleManager::class.java).applicationLocales=LocaleList.forLanguageTags(tag)
       else{prefs.edit().putString("uiLanguage",tag).apply();recreate()}
      }
     })
    }
   }
  }
 }
 override fun onCreate(state:Bundle?){
  super.onCreate(state)
  setContent {
   val dark=isSystemInDarkTheme()
   val colors=if(Build.VERSION.SDK_INT>=31){
    if(dark)dynamicDarkColorScheme(this) else dynamicLightColorScheme(this)
   }else if(dark)darkColorScheme(primary=Color(0xff98d6b3),primaryContainer=Color(0xff174e3c),onPrimaryContainer=Color.White)
   else lightColorScheme(primary=Color(0xff1c674c),primaryContainer=Color(0xffc1eed4),onPrimaryContainer=Color(0xff103d2d))
   MaterialTheme(colorScheme=colors){
    Surface(Modifier.fillMaxSize()){
     var picker by remember{mutableStateOf(false)}
     Column(Modifier.systemBarsPadding().padding(horizontal=22.dp)){
      Spacer(Modifier.height(28.dp))
      Row(Modifier.fillMaxWidth(),verticalAlignment=Alignment.CenterVertically){
       Text(if(picker)getString(R.string.apps) else getString(R.string.app_name),modifier=Modifier.weight(1f),style=MaterialTheme.typography.headlineMedium,fontWeight=FontWeight.Medium)
       if(!picker)LanguageMenu()
      }
      Spacer(Modifier.height(18.dp))
      if(picker)AppList{picker=false} else Dashboard{picker=true}
     }
    }
   }
  }
 }
 @Composable fun Dashboard(select:()->Unit){
  val connected by Link.status.collectAsState()
  val busy by Link.running.collectAsState()
  var mac by remember{mutableStateOf(prefs.getString("mac","").orEmpty())}
  var content by remember{mutableStateOf(prefs.getBoolean("content",false))}
  val granted=Build.VERSION.SDK_INT<31||checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT)==PackageManager.PERMISSION_GRANTED
  val devices=remember(refresh,granted){runCatching{getSystemService(BluetoothManager::class.java).adapter.bondedDevices.filter{matchesLink(it.name,it.address)||it.address==prefs.getString("selectedLink",null)}.map{it.address}}.getOrDefault(emptyList())}
  val listener=getSystemService(NotificationManager::class.java).isNotificationListenerAccessGranted(ComponentName(this,Listener::class.java))
  val count=prefs.all.count{it.key.startsWith("allow:")&&it.value==true}
  val colors=MaterialTheme.colorScheme
  Column(Modifier.verticalScroll(rememberScrollState()),verticalArrangement=Arrangement.spacedBy(12.dp)){
   Surface(shape=RoundedCornerShape(28.dp),color=colors.primaryContainer){
    Column(Modifier.fillMaxWidth().padding(22.dp),verticalArrangement=Arrangement.spacedBy(10.dp)){
     Text(if(busy&&mac.isNotEmpty())linkName(mac) else "SPF-I     /     BLUETOOTH",style=MaterialTheme.typography.labelMedium,letterSpacing=2.sp)
     Text(getString(connected),style=MaterialTheme.typography.headlineSmall)
     if(!busy){
      if(!granted)Text(getString(R.string.nearby))
      else if(devices.isEmpty())Text(getString(R.string.instructions))
      if(granted){
       if(Build.VERSION.SDK_INT<31&&devices.isEmpty())Text(getString(R.string.location),style=MaterialTheme.typography.bodySmall)
       if(hint.isNotBlank())Text(hint)
       if(devices.isNotEmpty()||scanning)TextButton({if(scanning)stopScan() else scan()},enabled=pairing.isEmpty()){Text(if(scanning)getString(R.string.stop_scan) else getString(R.string.other_devices))}
       for((addr,name) in found.toMap().entries.sortedByDescending{it.value.startsWith("SPF-I",true)}){
        if(addr in devices)continue
        OutlinedButton({
         stopScan()
         val ok=runCatching{adapter.getRemoteDevice(addr).createBond()}.getOrDefault(false)
         if(ok){pairing=addr;prefs.edit().putString("selectedLink",addr).apply();hint=getString(R.string.check_code)}
         else hint=getString(R.string.system_pair)
        },enabled=pairing.isEmpty()){Text(getString(R.string.pair,if(matchesLink(name,addr))name else "$name · "+suffix(addr)))}
       }
      }
      for(addr in devices)Row(Modifier.fillMaxWidth().clickable{mac=addr;prefs.edit().putString("mac",addr).apply()},verticalAlignment=Alignment.CenterVertically){
       RadioButton(addr==mac,null);Text("   "+linkName(addr),Modifier.padding(vertical=12.dp))
      }
     }
     Button(onClick={
      when{
       busy->stopService(Intent(this@MainActivity,Relay::class.java))
       !granted->permissions.launch(arrayOf(Manifest.permission.BLUETOOTH_CONNECT))
       devices.isEmpty()->scan()
       else->{
        stopScan()
        if(Build.VERSION.SDK_INT>=33&&checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED)
         permissions.launch(arrayOf(Manifest.permission.POST_NOTIFICATIONS))
        startForegroundService(Intent(this@MainActivity,Relay::class.java))
       }
      }
     },enabled=busy||!granted||(!scanning&&pairing.isEmpty()&&(devices.isEmpty()||mac in devices))){
      Text(when{busy->getString(R.string.disconnect);!granted->getString(R.string.allow);scanning->getString(R.string.scanning);pairing.isNotEmpty()->getString(R.string.pairing);devices.isEmpty()->getString(R.string.scan);else->getString(R.string.connect)})
     }
    }
   }
   Text(getString(R.string.section),color=colors.primary,style=MaterialTheme.typography.labelLarge,modifier=Modifier.padding(start=12.dp,top=10.dp))
   Surface(shape=RoundedCornerShape(24.dp),color=colors.surfaceContainer){
    Column{
     ListItem(headlineContent={Text(getString(R.string.access))},trailingContent={Text(if(listener)getString(R.string.allowed) else getString(R.string.grant))},modifier=Modifier.clickable{startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS))},colors=ListItemDefaults.colors(containerColor=Color.Transparent))
     ListItem(headlineContent={Text(getString(R.string.apps))},trailingContent={Text(getString(R.string.count_apps,count))},modifier=Modifier.clickable{select()},colors=ListItemDefaults.colors(containerColor=Color.Transparent))
     ListItem(headlineContent={Text(getString(R.string.content))},supportingContent={Text(getString(R.string.privacy))},trailingContent={Switch(content,{content=it;prefs.edit().putBoolean("content",it).apply();Link.lines.clear()})},colors=ListItemDefaults.colors(containerColor=Color.Transparent))
    }
   }
   OutlinedButton({Link.send(getString(R.string.test_message))},Modifier.fillMaxWidth(),enabled=connected==R.string.online){Text(getString(R.string.test))}
   Text(getString(R.string.info),style=MaterialTheme.typography.bodySmall,color=colors.onSurfaceVariant,modifier=Modifier.padding(12.dp))
   TextButton({startActivity(Intent(Settings.ACTION_BLUETOOTH_SETTINGS))}){Text(getString(R.string.settings))}
   Spacer(Modifier.height(12.dp))
  }
 }
 @Composable fun AppList(done:()->Unit){
  BackHandler{done()}
  var q by remember{mutableStateOf("")}
  val apps by produceState(emptyList<Pair<String,String>>()){
   value=withContext(Dispatchers.IO){
    packageManager.queryIntentActivities(Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER),0)
     .filter{it.activityInfo.packageName!=packageName}.distinctBy{it.activityInfo.packageName}
     .map{it.activityInfo.packageName to it.loadLabel(packageManager).toString()}.sortedBy{it.second}
   }
  }
  Row(verticalAlignment=Alignment.CenterVertically){
   OutlinedTextField(q,{q=it},Modifier.weight(1f),singleLine=true,placeholder={Text(getString(R.string.search))},shape=RoundedCornerShape(25.dp))
   TextButton({done()}){Text(getString(R.string.done))}
  }
  LazyColumn{
   items(apps.filter{it.second.contains(q,true)||it.first.contains(q,true)},key={it.first}){(pkg,label)->
    var allow by remember{mutableStateOf(prefs.getBoolean("allow:$pkg",false))}
    ListItem(headlineContent={Text(label)},supportingContent={Text(pkg,maxLines=1)},trailingContent={Switch(allow,{allow=it;prefs.edit().putBoolean("allow:$pkg",it).apply();Link.lines.clear()})})
   }
  }
 }
}
