# Restored online multiplayer — investigation

Question: can the recomp connect to the still-running original Xbox 360
Xbox Live servers, using dummy accounts if needed?

## Short answer

- **Official Xbox Live from a PC recomp: no.** Not an account problem — an
  authentication problem. Xbox Live on Xbox 360 authenticates the *console*:
  TLS to Microsoft's servers uses client certificates burned into the
  console's keyvault, and the title session token is issued against that
  hardware identity. A PC build has no console certificates, and there is no
  legitimate way to mint them. Creating dummy Microsoft accounts does not
  help: the account is not the missing piece, the hardware credential is.
  (ReXGlue already fakes a signed-in local profile; that is only local.)
- **Insignia: no (for this game).** Insignia restores original-Xbox Live
  (including backwards-compatible titles on a 360). Its own status page
  states it does not currently support any Xbox 360 titles, and Castle
  Crashers (XBLA) is a native 360 title, not a BC OG-Xbox title.
- **The realistic restored-online path: recomp ↔ recomp sessions**, in the
  style of [Xenia Netplay](https://github.com/AdrianCassar/xenia-canary):
  replace the guest-facing session APIs the game calls (XAM/XNet session
  create/search/join, QoS, member lists) with our own matchmaking +
  UDP transport, so Windows/macOS/Linux copies of this recomp play together.
  Xenia Netplay does this for 500+ titles over the internet (via the
  self-hostable Xenia-WebServices REST API) and on LANs.
- **System Link / XLink Kai:** only helps titles with a System Link mode.
  Castle Crashers on 360 exposes Xbox LIVE sessions, not System Link, so a
  Kai tunnel has nothing in the original game to tunnel. Checked directly
  (2026-12-16): Castle Crashers is **not** in XLink Kai's verified
  216-title Xbox 360 System Link list, and the Switch remaster's LAN mode
  is listed as not working over Kai. (The existing Castle-Crashers-X
  original-Xbox port removed online play entirely.)
- **Fan rendezvous that exists today:** Xenia Netplay's public
  Xenia-WebServices instance lists live sessions publicly and the protocol
  is self-hostable by anyone — a future recomp netplay shim could adopt
  the same public rendezvous for discovery (players host nothing), with
  direct-IP/VPN/LAN as serverless fallbacks. Caveat: the public instance
  is a demo-grade fan host; treat it as a convenience discovery layer,
  never as required infrastructure.

## Are the official servers even up?

Yes, partly: Xbox Live for Xbox 360 still authenticates in 2026 for many
titles (Microsoft ended marketplace purchases and new feature work, but the
service was not switched off wholesale; individual publishers' dedicated
servers vary by title). That makes the hardware-auth wall above the binding
constraint, not server availability. It also means a real console can still
host/join official Castle Crashers sessions today — the recomp just cannot
join those sessions without a console's credentials.

## Can we use Xenia Netplay?

Yes, as infrastructure — not as a drop-in. Xenia Netplay (AdrianCassar's
fork) splits into two halves, and only the first is reusable by a recomp:

1. **Xenia-WebServices** (NestJS/Mongo, self-hostable, public instance
   currently serving at `xenia-netplay-2a0298c0e3f4.herokuapp.com`): a
   REST session API mirroring Live session semantics — create, search,
   join, leave, migrate, heartbeat, session properties/contexts. This is
   just a rendezvous/state service; anyone can run it, players host
   nothing.
2. **The emulator client** (`XLiveAPI`/`XSession` in the fork): translates
   guest XNet/XSession calls to that REST API and bridges guest UDP
   packets directly peer-to-peer. Gameplay packets themselves are the
   game's own — no protocol translation.

For this recomp the integration is: implement a clean-room WebServices
client in the ReXGlue layer (REST session ops + fake XAM session results
pointed at real peers; guest UDP then flows host-to-host through the SDK
socket layer). Xenia is GPLv3 — reimplement from the API behaviour, do
not copy its client code. Full interop with Xenia *instances* (same
session semantics, fake secure-device association) is a stretch goal
after recomp↔recomp works. Castle Crashers specifically is untested on
Xenia Netplay (their "500+ games in some capacity" list), so step 1 must
start by logging exactly which session APIs this title calls.

## Hosting decision: rendezvous ≠ game server

Castle Crashers sessions are peer-hosted (one player's machine runs the
session; gameplay packets go directly between players). No dedicated game
server is ever needed. The only always-on piece worth pre-hosting is a
**rendezvous** — session discovery/matchmaking state (who is in which
lobby, heartbeats) — which is tiny and ephemeral:

- **Pre-hosted rendezvous (default, for easy online):** ship a default
  rendezvous URL in the recomp pointing at a small hosted instance
  (Xenia-WebServices compatible; a minimal in-memory implementation is
  enough — sessions expire on heartbeat timeout). Players press the
  original **Xbox LIVE Game** tab and sessions just appear. Fallbacks if
  it is down: Xenia's public instance, then LAN/direct-IP below.
- **LAN play inside the LIVE Game tab:** the original game has no LAN
  menu — its multiplayer entry is Xbox LIVE Game, answered by our fake
  session layer. Over a LAN (or VPN/direct-IP), session search returns
  peers found by broadcast/mDNS or entered by code/IP, so LAN play *is*
  LIVE Game-tab play from the player's side. No separate menu, no game
  code changes.

So: pre-host discovery for one-click internet play; never host gameplay.

## Implementation status (1.2 foundation, measured in-game)

Traced live on macOS (guest → LIVE Game → Create Match):

1. **Sign-in gate** — bypassed (`sub_82053C70` r7 cleared, `sub_820B5A00`
   wrapper reports Live). Without this the tab stops at the sign-in blade.
2. **Privilege gate** — bypassed (`sub_820B5A10` helper forced allowed;
   privileges 254/252 were returning error `0x4DD`). Without this:
   "this gamer profile does not have multiplayer privileges".
3. **LIVE init** (`sub_8213BC30`) then succeeds; session natives are
   AS-dispatched: `ShowSignInScreen` 157, `IsLocalPlayerInSession` 162,
   `IsPlayerSignedIn` 163, `JoinSession` 165, `LeaveSession` 166,
   `StartSession` 167, `EndSession` 168.
4. **Create Match** reaches `XGISessionCreate` → `XGISessionJoinLocal` →
   QoS listen (handle returned), then the SDK's XGI router logs
   `Unimplemented XGI message app=FB msg=000B0013` and the guest deletes
   the session ("game cancelled"). **This SDK gap is the next blocker** —
   it needs an SDK-level fix (implement message `0x000B0013` in rexxam's
   XGI handling) or a guest-middleware intercept at `StartSession`.

Included in 1.2: the hooks above (LIVE tab fully navigable: Quick Match
search works and correctly finds no sessions yet), the rendezvous server
(`server/`), and `[netplay]` settings. Not yet: session transport
(Create/Join completing against a rendezvous peer).

## Plan (recomp ↔ recomp)

1. **Instrument first.** Log every XAM/XNet export the title calls during
   "Xbox LIVE Game" flows (session create/search/join, QoS listen/respond,
   send/receive, voice). Castle Crashers' ActionScript drives menus; the
   native layer owns sessions.
2. **Fake session layer in the SDK app**, not in generated code: guest
   session APIs backed by a small rendezvous service (self-hostable single
   binary; no account system — display names come from local profiles,
   exactly like the offline fake sign-in).
3. **Transport:** UDP with per-member reliability where the game expects it,
   UPnP/NAT traversal, direct-IP join as fallback. Match lockstep/determinism
   expectations of the title before adding rollback — measure first.
4. **Cross-play:** the same build matrix (Win/macOS/Linux) joins the same
   sessions; protocol versioned in the rendezvous handshake.

This is the biggest item on the roadmap and deliberately last: everything
else (input, resolution, saves) must be solid first, which it now is.
