#pragma once
#include <ArkOS.h>
namespace Desk { namespace Updates {
enum class State { Idle, Checking, Current, Offered, Writing, Complete, Failed };
State state();
bool parse(const char* text,const char* profile);
void poll(const char* desktop,bool protectedBoot);
void check();
void accept();
void dismiss();
bool prompt();
unsigned percent();
const char* version();
} }
