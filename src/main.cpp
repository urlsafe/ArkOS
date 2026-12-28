#include <ArkOS.h>
#include "modules/StatusLog.h"
#ifndef ARKOS_MINIMAL_EXAMPLE
#include <RunRun.h>
SET_LOOP_TASK_STACK_SIZE(24576)
#endif

static StatusLog statusLog;

void setup() {
    Ark::os.attach(statusLog);
#ifdef ARKOS_MINIMAL_EXAMPLE
    Ark::os.begin(Ark::desktop(),true);
#else
    Ark::os.begin(Desk::startup(Ark::desktop()),true);
#endif
}

void loop() {
    Ark::os.loop();
}
