# 0.3.1 development continuation — bounded Core corrections

2026-12-02. Base: 0.3.0-dev, commit 7ac5b17, tag baseline/0.3.0-dev; original delivery
ZIP hash caf9762ebf7093b4523e42bc608e940e335e0b5a25314182bed60c2b7dd41fa0.
No game version detection or new game address patch is in scope. Experimental defaults stay off.

1. Run all seven existing CTest suites before source changes. Restore the real toolchain from
   hash-verified packages. Preserve the original archive and history.
2. Reproduce DirectInput acquisition state bugs through actual proxy source: direct Acquire
   after focus loss without an intervening read, Poll after loss/capture failure, and native
   setters after an original-interface alias unacquires the device. Reconcile only Raw state;
   the original DirectInput must remain authoritative once handed over. Test fallback failures.
3. Reproduce an inactive/native consumer changing the global legacy target. Publish a cooperative
   window only on successful Raw acquisition, not on an unacquired/native SetCooperativeLevel.
   Keep current single game-window legacy policy; do not claim arbitrary multiwindow emulation.
4. Reproduce wheel coordinates after client clamping, combined vertical/horizontal flags and
   silent PostMessage failure. Keep wheel coordinates in screen space, forward each indicated
   wheel once, commit last cursor position only on successful post and aggregate failed posts.
   Failed button/wheel messages are diagnosed, never replayed as delayed artificial clicks.
5. Add focused failing tests, fix one cause at a time, run the full regression suite, sanitizers,
   static analysis and a fresh clean Windows x86 Release build. Validate PE/version/imports/hashes.
6. Update current status/reports and package source/baselines/Git history/ASI/INI/tests/logs/notices.
   Native Windows/GTA/mod/hardware validation remains a separate unexecuted gate on this host.

Primary contracts: Microsoft DirectInput Acquire/Poll/SetCooperativeLevel, WM_MOUSEWHEEL/
WM_MOUSEHWHEEL, PostMessageW. URLs and concrete results go into the continuation review.
This is implementation within the already authorized development scope, not another planning-only delivery.
