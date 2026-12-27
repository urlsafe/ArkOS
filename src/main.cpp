#include <ArkOS.h>
#include "modules/StatusLog.h"
#ifdef ARKOS_INSTALLER
SET_LOOP_TASK_STACK_SIZE(24576)
#endif

static StatusLog statusLog;

void setup() {
    Ark::os.attach(statusLog);
    Ark::os.begin(Ark::desktop(), true);
}

void loop() {
    Ark::os.loop();
}
