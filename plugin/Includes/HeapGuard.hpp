#pragma once
// Guard for the C library's number-to-text memory (newlib's Bigint free lists, used by
// printf's %f/%g). Tester crashes after Hala's grand trial (Windows beta.23, likely Android
// beta.24) found those lists overwritten with text: _Balloc then zeroed ~700k addresses and
// the game hung. Each frame this checks the lists; on damage it logs the bytes around them
// once (to name the writer) and clears them, which only costs a few cached numbers.
#include <string>

namespace OneScreen
{
    // "" when the lists are fine; otherwise a log entry (first damage only) and they're cleared.
    std::string HeapGuardFrame(void);
    // For the "heapguard" debug command: the lists' address and state.
    std::string HeapGuardStatus(void);
    // Test only: write text over the lists, as the crash did.
    void HeapGuardBreakForTest(void);
    // Test only: point the list array pointer at text, as a player's crash (beta.25) did.
    void HeapGuardBreakPointerForTest(void);
}
