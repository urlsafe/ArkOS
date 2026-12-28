#pragma once
#include "ArkOS.h"

namespace Ark { namespace Boot {
enum class Screen { Check, Ready, KernelError, DeskError, Panic, Safe, Destroyed, Warning, Setup, SetupError,
                    Hi, Aurora, InitError, ProtectionError, NoDesk, Search, Found, Missing };
void show(Screen screen, const char* message = nullptr);
void start();
bool poll(Desktop& desktop);
bool skipped();
const char* sensor();
} }
