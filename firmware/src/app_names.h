// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace AppNames {
struct Name {const char *ios,*android,*zh,*en;};
static constexpr Name names[]={
 {"","","",""},
 {"com.tencent.xin","com.tencent.mm","微信","WeChat"},
 {"com.tencent.mqq","com.tencent.mobileqq","QQ","QQ"},
 {"com.sina.weibo","com.sina.weibo","微博","Weibo"},
 {"com.tencent.wework","com.tencent.wework","企业微信","WeCom"},
 {"com.ss.iphone.lark","com.ss.android.lark","飞书","Feishu"},
 {"com.laiwang.DingTalk","com.alibaba.android.rimet","钉钉","DingTalk"},
 {"com.xingin.discover","com.xingin.xhs","小红书","REDnote"},
 {"com.ss.iphone.ugc.Aweme","com.ss.android.ugc.aweme","抖音","Douyin"},
 {"com.jiangjia.Juni","com.smile.gifmaker","快手","Kuaishou"},
 {"tv.danmaku.bilianime","tv.danmaku.bili","哔哩哔哩","Bilibili"},
 {"com.zhihu.ios","com.zhihu.android","知乎","Zhihu"},
 {"com.douban.frodo","com.douban.frodo","豆瓣","Douban"},
 {"com.zhiliaoapp.musically","com.zhiliaoapp.musically","TikTok","TikTok"},
 {"com.burbn.instagram","com.instagram.android","Instagram","Instagram"},
 {"com.facebook.Facebook","com.facebook.katana","Facebook","Facebook"},
 {"com.toyopagroup.picaboo","com.snapchat.android","Snapchat","Snapchat"},
 {"com.atebits.Tweetie2","com.twitter.android","X","X"},
 {"com.burbn.barcelona","com.instagram.barcelona","Threads","Threads"},
 {"com.reddit.Reddit","com.reddit.frontpage","Reddit","Reddit"},
 {"net.whatsapp.WhatsApp","com.whatsapp","WhatsApp","WhatsApp"},
 {"com.facebook.Messenger","com.facebook.orca","Messenger","Messenger"},
 {"ph.telegra.Telegraph","org.telegram.messenger","Telegram","Telegram"},
 {"com.hammerandchisel.discord","com.discord","Discord","Discord"},
 {"org.whispersystems.signal","org.thoughtcrime.securesms","Signal","Signal"},
 {"jp.naver.line","jp.naver.line.android","LINE","LINE"},
};
static unsigned char find(const unsigned char* s,unsigned n,bool ios){
 for(unsigned i=1;i<sizeof names/sizeof names[0];++i){
  auto id=ios?names[i].ios:names[i].android;
  unsigned j=0;
  while(j<n&&id[j]&&s[j]==(unsigned char)id[j])++j;
  if(j==n&&!id[j])return i;
 }
 return 0;
}
}
