#pragma once
#include "Package.h"

namespace Desk {
// Slots are separate records. A desktop change never rewrites an application.
class Launcher {
public:
    static constexpr int Capacity=6;
    void scan();
    int find(const char* id) const;
    const char* id(int i) const { return name(i)?installed[i].id:nullptr; }
    const char* key(int i) const;
    const char* installPackage(const char* hash=nullptr);
    bool remove(int index);
    int count() const { return total; }
    const char* name(int i) const { return i>=0 && i<total ? installed[i].name : nullptr; }
    const char* caption(int i,bool compact=false) const;
    void menu();
    void shop();
    void tools(bool update=false);
    void launch(int index);
    bool active() const { return mode!=Mode::Closed; }
    void repaint();
    void event(const Ark::Event& e);
    void tick(uint32_t now);
private:
    enum class Mode { Closed, Library, Wait, Fetch, Catalog, Trust, Details, Remove, Message, Running, Tools };
    Mode mode=Mode::Closed;
    int total=0, first=0, focus=0, selected=0, pressed=-1;
    int slots[Capacity]{};
    Profile installed[Capacity]{};
    uint32_t since=0;
    const char* status=nullptr;
    int running=-1;
    int entries() const;
    int rows() const;
    const char* title() const;
    const char* row(int i) const;
    void choose(int i);
    void show(Mode next, const char* message=nullptr);
    void fetch(const Item* item);
    void install();
    void result(bool success);
};
extern Launcher launcher;
}
