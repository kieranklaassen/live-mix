---
'@kieranklaassen/live-mix': patch
---

Streaming loudness metering takes less elapsed time to process 128-frame stereo blocks with periodic meter reads. The true-peak detector skips filter phases whose output cannot exceed the peak already measured.
