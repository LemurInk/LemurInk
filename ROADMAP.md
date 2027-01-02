# PocketInk roadmap

1. **EEGOREAD A4** — document real panel and USB identifiers, factory flash layouts and a verified recovery route. Continue the bench checklist after the owner's scoped v0.1.5 approval; do not claim unrecorded tests as complete.
2. **Other readers** — compare the retail Lite board with the lightless A4 profile. Validate Metalio E-Ink 4 and Xteink variants independently, including controller revisions and power consumption.
3. **Distribution** — resolve third-party source obligations, configure protected environments, run GitHub CI and obtain approval for release and DNS changes.
4. **OTA (A4 verified privately)** — the owner reports a successful manual stable update and controlled rollback on the frontlit A4 using a private HTTPS endpoint, trusted device/layout metadata and image digest checks before switching slots. Public OTA is enabled only for the scoped stable frontlit A4 `v0.1.5` release; test the current candidate's interrupted downloads, power loss and rollback during physical acceptance.
