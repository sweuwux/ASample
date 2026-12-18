#pragma once


#include <unistd.h>

namespace bridge {


    void requestStoragePerm();
    inline bool hasStoragePerm() { return access("/sdcard", W_OK) == 0; }

}