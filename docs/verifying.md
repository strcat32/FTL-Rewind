# Verifying a demo

Verifying replays a demo from its start, unseen, and checks that it is a real, unedited run: every state hash, every
save, the run's result and summary. An edited demo fails.

**In the game:** pick a demo in the demo browser and click **VERIFY**. Escape stops it. The result shows in a
notice; the report is written beside the demo as `<demo>.verify.json`.

**From the command line:**

```
FTLGame.exe -verify "C:\Demos\run.dem" "C:\Demos\run.verify.json"
```

On Linux: `./FTLRewind -verify run.dem run.verify.json`. The report path is optional. Your profiles and settings
aren't touched, and several checks can run at once.

A demo recorded with other rules (mods, another game file) is verified with its own game file. Without it, VERIFY
offers **VERIFY ANYWAY**: the check runs under your rules and writes its report, to see where it differs. That
result is never "verified".

| Exit code | Meaning |
|---|---|
| 0 | Verified |
| 1 | Not verified: the report says what differs and where |
| 2 | Couldn't be checked: not a demo, or one of another game or a newer FTL: Rewind |

More: [Verifying in the full guide](usage.md#verifying-a-demo) (what is checked, the report, more switches)
