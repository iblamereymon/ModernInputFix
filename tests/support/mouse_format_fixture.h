#pragma once
#include <dinput.h>
struct MouseFormatFixture {
    DIOBJECTDATAFORMAT objects[11]{};
    DIDATAFORMAT format{};
    explicit MouseFormatFixture(bool extended = false) {
        const GUID *guids[] = {&GUID_XAxis,  &GUID_YAxis,  &GUID_ZAxis, &GUID_Button,
                               &GUID_Button, &GUID_Button, &GUID_Button};
        for (unsigned i = 0; i < (extended ? 11u : 7u); ++i) {
            objects[i].pguid = i < 3 ? guids[i] : nullptr; // SDK standard formats use anonymous buttons.
            objects[i].dwOfs = i < 3 ? i * 4 : 12 + i - 3;
            objects[i].dwType = DIDFT_ANYINSTANCE | (i < 3 ? DIDFT_AXIS : DIDFT_BUTTON);
            if (i == 2 || i >= 5)
                objects[i].dwType |= 0x80000000u;
        }
        format.dwSize = sizeof(format);
        format.dwObjSize = sizeof(DIOBJECTDATAFORMAT);
        format.dwFlags = DIDF_RELAXIS;
        format.dwDataSize = extended ? sizeof(DIMOUSESTATE2) : sizeof(DIMOUSESTATE);
        format.dwNumObjs = extended ? 11 : 7;
        format.rgodf = objects;
    }
};
