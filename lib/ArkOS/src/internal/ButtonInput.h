#pragma once
namespace Ark {
struct ButtonInput {
    struct Key {
        bool raw=false,down=false,held=false;
        uint32_t change=0,since=0;
        bool sample(int pin,uint32_t now,EventType& result,EventType click,EventType hold) {
            bool level=digitalRead(pin)==LOW;
            if (raw!=level) { raw=level; change=now; }
            if (down!=raw && now-change>=25) {
                down=raw;
                if (down) { held=false; since=now; }
                else if (!held) { result=click; return true; }
            }
            if (down && !held && now-since>=550) { held=true; result=hold; return true; }
            return false;
        }
    } a,b;
    bool encoder=false;
    void begin() {
        pinMode(ARK_A,INPUT_PULLUP);
#ifdef ARKOS_TEMBED
        pinMode(46,OUTPUT); digitalWrite(46,HIGH);
        pinMode(2,INPUT_PULLUP); pinMode(1,INPUT_PULLUP); encoder=digitalRead(2);
#else
        pinMode(ARK_B,INPUT_PULLUP);
#endif
    }
    bool poll(EventType& e) {
        auto now=millis();
        if (a.sample(ARK_A,now,e,EventType::Select,EventType::Home)) return true;
#ifdef ARKOS_TEMBED
        bool rising=!encoder && digitalRead(2);
        encoder=digitalRead(2);
        if (rising) e=digitalRead(1)?EventType::Previous:EventType::Next;
        return rising;
#else
        return b.sample(ARK_B,now,e,EventType::Next,EventType::Previous);
#endif
    }
};
}
