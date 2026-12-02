#include "config.h"
#include <cstdio>
#include <cstdlib>
#include <string>
static void check(bool ok,const char* s){if(!ok){std::fprintf(stderr,"FAIL: %s\n",s);std::exit(1);}}
int main(){
 auto s=mif::ParseSettings("");check(s.enabled&&s.rawInput&&!s.debug&&s.logErrors,"missing defaults");
 s=mif::ParseSettings("\xEF\xBB\xBF[general]\r\nSchemaVersion=1\r\nEnabled=0\n[RawInput]\nEnabled=0\n[Debug]\nEnabled=1\nLogErrors=0\n");check(!s.enabled&&!s.rawInput&&s.debug&&!s.logErrors&&s.issues==0,"effective keys and BOM");
 s=mif::ParseSettings("[General]\nEnabled=NaN\n[RawInput]\nEnabled=inf\n[Debug]\nEnabled=2\nLogErrors=-1\n");check(s.enabled&&s.rawInput&&!s.debug&&s.logErrors&&s.invalidValues==4,"invalid/nonfinite flags");
 s=mif::ParseSettings(" [ GENERAL ] \n enabled = 0 \nENABLED=1\n");check(!s.enabled&&s.duplicateKeys==1,"first duplicate wins");
 s=mif::ParseSettings("[General]\nSchemaVersion=3\nEnabled=1\n");check(!s.enabled&&!s.schemaSupported,"future schema fails closed");
 s=mif::ParseSettings("[Sensitivity]\nSensitivityX=2.0\n[RawInput]\nBufferedInput=1\n");check(s.unknownKeys==0&&s.rawInput&&s.bufferedInput&&s.sensitivityX==2.0,"new effective keys parsed");
 s=mif::ParseSettings("[General]\nEnabled=1garbage\ninvalid line\n");check(s.enabled&&s.invalidValues==1&&s.malformedLines==1,"trailing tokens and malformed line");
 const char binary[]="[General]\nEnabled=0\0\nEnabled=1";s=mif::ParseSettings(std::string_view(binary,sizeof(binary)-1));check(!s.enabled&&s.issues,"embedded NUL");
 s=mif::ParseSettings(std::string(65537,'x'));check(!s.enabled&&s.issues,"oversized input");
 s=mif::ParseSettings("[General]\nSchemaVersion=999999999999999999999\n");check(!s.enabled&&!s.schemaSupported,"schema overflow");
 std::puts("PASS: configuration validation (10 scenarios)");
}
