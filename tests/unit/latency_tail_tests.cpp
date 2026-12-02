#include "latency_metrics.h"
#include <cstdio>
int main(){mif::LatencySnapshot s;s.count=1000;s.bins[0]=998;s.bins[7]=2;
 if(s.PercentileUpperPermille(999)!=127||s.PercentileUpperPermille(998)!=0||s.PercentileUpperPermille(1001)!=0)return 1;
 s={};if(s.PercentileUpperPermille(999)!=0)return 1;
 std::puts("PASS: P99.9 histogram tail and invalid/empty percentiles");
}
