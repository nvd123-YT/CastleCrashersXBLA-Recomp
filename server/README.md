# Rendezvous server (pre-hosted discovery for online play)

Session discovery only — **no gameplay traffic, no accounts, no game
server**. Players' recomp clients create/search/join sessions here,
exchange endpoints, then play peer-to-peer directly (host player's
machine runs the session, as on the original Xbox LIVE).

## Run it

```bash
python3 server/rendezvous.py --port 8787
# or: docker build -t cc-rendezvous server && docker run -p 8787:8787 cc-rendezvous
```

Stdlib-only Python 3.10+, in-memory sessions (heartbeat TTL 30s), no
database. Put it behind HTTPS for public use (any reverse proxy or
platform TLS terminator); clients accept `http://` and `https://` URLs.

## Point the recomp at it

Settings (F4 overlay or `settings.toml`):

```toml
[netplay]
rendezvous_url = "https://your-host.example/cc"
enabled = true
```

Empty `rendezvous_url` = no rendezvous (LAN/direct-IP discovery only).
The client also accepts the `CC_RENDEZVOUS_URL` environment variable.

## API

See the docstring in `rendezvous.py`. Sessions are plain JSON with
verbatim `properties` passthrough (level/mode flags etc. ride along
without server changes).
