# Verified server list

The Steam master list for Counter-Strike 1.6 is flooded by fake / redirect
server farms, and each request is capped at 10,000 rows, so real servers are
crowded out before the browser even sees them. This robot builds a clean list:

1. fetches the complete Steam listing (Web API), excluding the farm IPs from
   each new request so the 10,000-row window fills with servers not yet seen;
2. drops farm IPs (64+ ports, or 10+ ports with cloned / random names);
3. queries every remaining server directly (A2S_INFO) and applies the rules:
   more than 32 slots or players, empty name / map, hostname pointing to
   another IP, every slot a bot, identity changing again and again, blocklist.

The GitHub workflow `serverlist.yml` runs it every 20 minutes and publishes
to the `serverlist` branch:

- `v1/servers/cstrike`: `gs <ip:port>` lines (Xash3D masterstatic format)
- `servers.json`: verified servers with name / map / players, and the banned
  ones with their reasons
- `farms.txt`: farm IPs
- `state.json`: history kept between runs

Client URL: `https://raw.githubusercontent.com/supakops/cs-ops/serverlist/v1/servers/cstrike`

Setup: repository secret `STEAM_WEB_API_KEY` (free key from
https://steamcommunity.com/dev/apikey). To ban a reported server, add it to
`blocklist.txt`; a real server caught by mistake goes in `allowlist.txt`.
Rules adapted from cs16browser (GPL-3.0, vuxsoftware), measured on a full
Steam listing.
