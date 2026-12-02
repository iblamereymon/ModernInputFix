#include "config.h"
#include <cstdio>
#include <cstdlib>
static void check(bool b) {
    if (!b)
        std::exit(1);
}
int main() {
    auto s = mif::ParseSettings(
        "[General]\nSchemaVersion=2\n[Sensitivity]\nEnabled=1\nSensitivityX=0.5\nSensitivityY="
        "2\nLinkAxes=0\n[DPI]\nMode=Auto\n[RawInput]\nBufferedInput=1\n");
    check(s.schemaSupported && s.sensitivity && s.sensitivityX == 0.5 && s.sensitivityY == 2 &&
          !s.linkAxes && s.bufferedInput);
    s = mif::ParseSettings(
        "[Sensitivity]\nSensitivityX=NaN\nSensitivityY=inf\n[General]\nSchemaVersion=1\n");
    check(s.schemaSupported && s.sensitivityX == 1 && s.sensitivityY == 1 && s.invalidValues == 2);
    s = mif::ParseSettings("[Sensitivity]\nSensitivityX=0\nSensitivityY=1000\n[DPI]\nMode=Force\n");
    check(s.sensitivityX == 1 && s.sensitivityY == 1 && s.invalidValues == 3);
    std::puts(
        "PASS: schema 1/2 compatibility, finite multiplier bounds and effective module settings");
}
