#include "dacom.h"
#include "DALib.h"
#include "common_id.h"
#include "common_ini.h"
#include "common_physys.h"

#include <cassert>
#include <cstdio>

extern "C" {
void Init_dacom();
void Init_x86math();
void Init_readfile();
void Init_system();
void Init_shading();
void Init_rendcomp();
void Init_engbase();
void Init_rpsdl();
void Init_soundstreamer();
void Init_soundmanager();
}

int main() {
    std::printf("=== Freelancer Native Port: Common (Physics/INI/IDs) Test ===\n");

    Init_dacom();
    Init_x86math();
    Init_readfile();
    Init_system();
    Init_shading();
    Init_rendcomp();
    Init_engbase();
    Init_rpsdl();
    Init_soundstreamer();
    Init_soundmanager();

    bool ok = DALib::Startup(nullptr, "bin/DACOM.INI");
    assert(ok);

    // 1. Test CreateID (CRC32 string hash used everywhere in Common)
    unsigned int id1 = CreateID("li_fighter");
    unsigned int id2 = CreateID("LI_FIGHTER");
    assert(id1 != 0 && id1 == id2);
    std::printf("[PASS] CreateID('li_fighter') == 0x%08X (case-insensitive)\n", id1);

    // 2. Test INI_Reader on real Freelancer CaMeRaS.iNi
    INI_Reader ini;
    assert(ini.open("data\\cameras.ini", false));
    int sectionCount = 0;
    while (ini.read_header()) {
        ++sectionCount;
    }
    ini.close();
    assert(sectionCount > 0);
    std::printf("[PASS] INI_Reader parsed %d sections from CaMeRaS.iNi\n", sectionCount);

    DALib::Shutdown(nullptr);
    std::printf(">>> ALL COMMON TESTS PASSED SUCCESSFULLY! <<<\n");
    return 0;
}
