#pragma once
// Qualification policy shared by the actual Windows host and portable tests.
constexpr int NativePipelineExit(bool structural,bool buffered,bool batch,unsigned inserted,
                                 bool received,bool movement) noexcept {
    if(!structural)return 1;
    if(!inserted||!received)return 77;
    if(!movement || (buffered&&!batch))return 1;
    return 0;
}
