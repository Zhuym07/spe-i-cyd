package cn.ckarfly.spfi
fun lineForDevice(s:String):String {
 val out=StringBuilder()
 var size=0
 for(c in s){
  if(c.isSurrogate()||c=='\u200d'||c=='\ufe0f')continue
  val ch=if(c.isISOControl()||c.isWhitespace())' ' else c
  if(ch==' '&&(out.isEmpty()||out.last()==' '))continue
  size+=if(ch.code<128)1 else if(ch.code<2048)2 else 3
  if(size>96)break
  out.append(ch)
 }
 return out.toString().trim()
}
