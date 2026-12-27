#include <ArkOS.h>
#include "modules/StatusLog.h"

static StatusLog statusLog;

void setup() {
    Ark::os.attach(statusLog);
    Ark::os.begin(Ark::desktop());
}

void loop() {
    Ark::os.loop();
}
