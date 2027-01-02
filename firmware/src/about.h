#pragma once
// Original project. Forks can add their own credits separately.
namespace About {
constexpr char project[] = "https://github.com/Zhuym07/spf-i-cyd";
constexpr char rednote[] = "@奶油水煮玉米粒";
constexpr char maker[] = "@CkarFly";
constexpr char version[] = "SPF-I v19.2.0";
void draw(){
 memset(pixels,0,sizeof pixels);
 Shelf::title(uiText("关于","About"),version);
 Shelf::text(16,38,"(C) 2026 Zhuym07 / CkarFly");
 Shelf::text(16,59,project,308);
 rect(12,81,296,1,3);
 Shelf::text(16,87,uiText("小红书","RedNote"));
 Shelf::text(130,87,rednote);
 Shelf::text(16,109,"MakerWorld");
 Shelf::text(130,109,maker);
 rect(12,130,296,1,3);
 Shelf::text(16,136,"GPL-3.0-only  +  7(b) / 7(c)");
 Shelf::text(16,158,uiText("代码可依许可再分发，不提供担保","Redistribution allowed. No warranty."));
 Shelf::text(16,180,uiText("仓库内查阅 LICENSE 和 TERMS.md","See repo LICENSE and TERMS.md"));

}
}
