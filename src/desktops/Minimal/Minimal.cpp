#include <ArkOS.h>

// A self-contained desktop. Only the public ArkOS header is needed.
class Minimal final : public Ark::Desktop {
public:
    const char* name() const override { return "Minimal"; }

    void begin() override {
        auto& screen = Ark::os.display;
        screen.fillScreen(TFT_BLACK);
        screen.setTextDatum(MC_DATUM);
        screen.setTextColor(TFT_CYAN, TFT_BLACK);
        screen.drawString("ArkOS / Minimal", 160, 78, 4);
        screen.setTextColor(TFT_WHITE, TFT_BLACK);
        if (Ark::russian()) Ark::Text::draw("Касание меняет яркость",72,158,TFT_WHITE,1,true);
        else screen.drawString("Tap to dim or brighten", 160, 166, 2);
        screen.setTextDatum(MC_DATUM);
        screen.drawString("ENG / RUS",160,211,2);
        drawTime();
    }

    void onEvent(const Ark::Event& event) override {
        switch (event.type) {
            case Ark::EventType::Tap:
                if (event.y>=190 && event.x>=104 && event.x<=216) {
                    if (Ark::setRussian(!Ark::russian())) begin();
                    break;
                }
                Ark::os.setBrightness(Ark::os.brightness() > 100 ? 64 : 255);
                break;
            case Ark::EventType::Home: Ark::os.setBrightness(255); break;
            case Ark::EventType::Minute: drawTime(); break;
            default: break;
        }
    }

private:
    void drawTime() {
        char time[6];
        Ark::os.clock.timeStr(time, sizeof time);
        Ark::os.display.fillRect(100, 100, 120, 40, TFT_BLACK);
        Ark::os.display.drawString(time, 160, 120, 4);
    }
};

Ark::Desktop& Ark::desktop() {
    static Minimal instance;
    return instance;
}
