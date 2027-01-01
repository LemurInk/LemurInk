# PocketInk roadmap

1. **EEGOREAD A4** — document real panel and USB identifiers, factory flash layouts and a verified recovery route. Complete the bench checklist before allowing public installation.
2. **Other readers** — compare the retail Lite board with the lightless A4 profile. Validate Metalio E-Ink 4 and Xteink variants independently, including controller revisions and power consumption.
3. **Distribution** — resolve third-party source obligations, configure protected environments, run GitHub CI and obtain approval for release and DNS changes.
4. **OTA (private A4 trial)** — the owner reports that a locally built `.bin` installs and boots on their EEGOREAD A4. The development image now has a manual stable update path using a private HTTPS endpoint, trusted device/layout metadata and image digest checks before switching slots. On the reader, verify a successful update and confirm that a controlled restart before the new firmware confirms its first boot returns to the previous slot. Test interrupted downloads and power loss before enabling public OTA.
