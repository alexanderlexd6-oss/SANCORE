# SA:COOP network layer (reused)

Copied from https://github.com/Karimov-Akbar/sa-coop-android (MIT, see LICENSE-SA-COOP): `src/common` (protocol, net,
NAT traversal, util, log, ini) and `src/server` (the host's server), plus ENet (MIT, `third_party/enet/LICENSE`).
Unmodified at the time of the copy (commit 7ca9b73). This is only the part that does not depend on the game.
The game binding (players, vehicles, missions) is written against our engine in this port, not taken from the mod.
