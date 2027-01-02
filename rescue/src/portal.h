#pragma once
#include "../../shared/join.h"
namespace Portal {
static bool local(){return Join::local(web);}
static void redirect(){Join::redirect(web);}
static void start(){Join::portal(web);}
using Join::stop;
using Join::tick;
}
