#pragma once
// Original project. Forks can add their own credits separately.
namespace About {
constexpr char project[] = "https://github.com/Zhuym07/spf-i-cyd";
constexpr char rednote[] = "@奶油水煮玉米粒";
constexpr char maker[] = "@CkarFly";
constexpr char version[] = "SPF-I v18-beta";
constexpr int left=112, right=216;
void menu(){
 rect(8,209,212,31,0);
 Shelf::btn(8,210,96,28,"返回待机");
 Shelf::btn(left,210,right-left,28,"关于");
}
void draw(){
 memset(pixels,0,sizeof pixels);
 Shelf::title("关于",version);
 Shelf::text(16,38,"(C) 2026 Zhuym07 / CkarFly");
 Shelf::text(16,59,project,308);
 rect(12,81,296,1,3);
 Shelf::text(16,87,"小红书");
 Shelf::text(130,87,rednote);
 Shelf::text(16,109,"MakerWorld");
 Shelf::text(130,109,maker);
 rect(12,130,296,1,3);
 Shelf::text(16,136,"GPL-3.0-only  +  7(b) / 7(c)");
 Shelf::text(16,158,"代码可依许可再分发，不提供担保");
 Shelf::text(16,180,"仓库内查阅 LICENSE 和 TERMS.md");
 Shelf::text(16,216,"同人项目  ·  非官方");
}
}
