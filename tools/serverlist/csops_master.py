#!/usr/bin/env python3
"""CS:OPS verified server list (prototype).

Builds a list of real Counter-Strike 1.6 servers, without the fake / redirect
farms that flood Valve's master, and writes it in the Xash3D FWGS
"masterstatic" format (v1/servers/cstrike, lines "gs <ip:port>").

Pipeline, run every 15-30 min (GitHub Actions cron):
  1. Steam Web API IGameServersService/GetServerList (capped at 10,000 rows per
     request, no paging). Each new request excludes the farm IPs already found
     with \\nor\\N\\gameaddr\\<ip>..., so the window fills with servers not yet
     seen, until a response comes back under the cap (= complete list).
  2. Listing-wide verdicts: farm IPs (volume, cloned or random names),
     hostnames repeated on many servers.
  3. Every remaining server is queried directly (A2S_INFO over UDP): only what
     the server itself answers counts, and a silent endpoint is not listed.
  4. Per-server rules: slots/players over the engine cap of 32, empty
     name/map/gamedir, hostname pointing to another public IP, every slot a
     bot, identity churn across runs, manual blocklist.

Heuristics and thresholds come from cs16browser (GPL-3.0, vuxsoftware), whose
rules were measured on a complete Steam listing (36,506 rows, ~2,500 real).

Needs: Python 3.9+, no dependency. Env: STEAM_WEB_API_KEY.
Usage:  python3 csops_master.py --out site --state state.json
"""
import argparse, ipaddress, json, os, re, select, socket, struct, sys, time
import urllib.parse, urllib.request
from collections import Counter, defaultdict

API = "https://api.steampowered.com/IGameServersService/GetServerList/v1/"
BASE_FILTER = r"\appid\10\gamedir\cstrike"
API_CAP = 10000          # measured hard cap of GetServerList
MAX_EXCLUDED = 250       # \nor\ exclusions accepted in one URL (259 ok, 333 -> HTTP 400)
MAX_ROUNDS = 15
ENGINE_MAX_SLOTS = 32
FARM_TTL = 24 * 3600     # a farm IP is judged again after a day (it may have changed hands)
FARM_MIN_ENDPOINTS = 10  # one IP: from here its names are examined
FARM_VOLUME = 64         # one IP: a farm by volume alone (largest real host seen: 18)
REPEATED_NAME = 6        # same hostname on this many servers (self + 5)
IP_FULL_MIN = 5          # answered servers on one IP: 80%+ exactly full = farm
IP_CLONE_MIN = 8         # answered servers on one IP: half+ named like servers of other IPs = farm
IP_CROWD_MIN = 10        # answered servers on one IP: 18+ human players each on average = farm
IP_CROWD_AVG = 18
CHURN_LIMIT = 3          # complete identity changes kept in history before ban

# ---------------------------------------------------------------- Steam list
# The listing is fetched in slices, each with its own 10,000-row cap and its own
# set of excluded farms (one request excludes at most MAX_EXCLUDED IPs): empty
# servers, servers with players that are not full, and full servers (where most
# farms sit). Each slice is (extra filter, extra condition of the \nor group).
SLICES = [(r"\noplayers\1", ""), (r"\empty\1\full\1", ""), ("", r"\full\1")]
# a slice still capped is split again on these yes/no keys (VAC, Linux, dedicated)
SPLIT_KEYS = [r"\secure\1", r"\linux\1", r"\dedicated\1"]

def fetch_round(key, excluded, extra="", nor_extra=""):
    flt = BASE_FILTER + extra
    n = len(excluded) + nor_extra.count("\\") // 2  # each condition is \\key\\value
    if n:
        flt += "\\nor\\%d" % n + nor_extra + "".join("\\gameaddr\\" + ip for ip in excluded)
    q = urllib.parse.urlencode({"key": key, "filter": flt, "limit": API_CAP})
    with urllib.request.urlopen(API + "?" + q, timeout=60) as r:
        return json.load(r).get("response", {}).get("servers", [])

def fetch_slice(key, farm_db, farms, extra, nor_extra):
    """Rounds of one slice: exclude the biggest farms (counted in this slice so
    far, else as last seen); farms found in new rows join the candidates. Stops
    when a response is under the cap (complete) or the exclusion set no longer
    changes (still capped: reported)."""
    rows, seen, excluded = [], set(), None
    name = (extra + " no" + nor_extra) if nor_extra else extra
    for rnd in range(MAX_ROUNDS):
        count = Counter(r["addr"].rsplit(":", 1)[0] for r in rows)
        pick = sorted(farms, key=lambda ip: -max(count.get(ip, 0), farm_db.get(ip, [0])[0]))[:MAX_EXCLUDED]
        if excluded is not None and set(pick) == set(excluded):
            print(f"  slice {name}: still capped", file=sys.stderr)
            return rows, True
        excluded = pick
        batch = fetch_round(key, excluded, extra, nor_extra)
        for s in batch:
            if s["addr"] not in seen:
                seen.add(s["addr"]); rows.append(s)
        print(f"  slice {name} round {rnd + 1}: {len(batch)} rows, {len(rows)} known", file=sys.stderr)
        if len(batch) < API_CAP:
            return rows, False
        farms |= farm_ips(rows)
    return rows, True

def fetch_sliced(key, farm_db, farms, extra, nor_extra, depth=0):
    rows, capped = fetch_slice(key, farm_db, farms, extra, nor_extra)
    if not capped or depth >= len(SPLIT_KEYS):
        return rows
    k = SPLIT_KEYS[depth]
    # "no" half: the key joins the \\nor group (excluded if any condition matches)
    halves = [(extra + k, nor_extra), (extra, nor_extra + k)]
    for e, n in halves:
        rows += fetch_sliced(key, farm_db, farms, e, n, depth + 1)
    return rows

def fetch_listing(key, farm_db):
    """farm_db: {ip: [endpoints seen, since]} of the farms already known."""
    rows, seen, farms = [], set(), set(farm_db)
    for extra, nor_extra in SLICES:
        for s in fetch_sliced(key, farm_db, farms, extra, nor_extra):
            if s["addr"] not in seen:
                seen.add(s["addr"]); rows.append(s)
    print(f"listing: {len(rows)} rows", file=sys.stderr)
    return rows

# ---------------------------------------------------------- listing verdicts
def is_random_token(name):
    name = name.strip()
    if not (12 <= len(name) <= 32) or not name.isascii() or not name.isalnum():
        return False
    cls = [0 if c.isdigit() else 1 if c.isupper() else 2 for c in name]
    flips = sum(a != b for a, b in zip(cls, cls[1:]))
    return flips * 3 >= len(name)

def farm_ips(rows):
    by_ip = defaultdict(list)
    for r in rows:
        by_ip[r["addr"].rsplit(":", 1)[0]].append((r.get("name") or "").strip())
    farms = set()
    for ip, names in by_ip.items():
        n = len(names)
        if n >= FARM_VOLUME:
            farms.add(ip)
        elif n >= FARM_MIN_ENDPOINTS:
            cloned = n - len(set(names))
            random_ = sum(map(is_random_token, names))
            if cloned * 2 >= n or random_ * 2 >= n:
                farms.add(ip)
    return farms

def answered_farm_ips(infos):
    """IP-level verdicts on what the servers answered themselves (measured
    20/12/2026: farms now claim 32 slots and a distinct name per port, so the
    listing rules miss them). Returns {ip: reason}."""
    by_ip, ips_of_name = defaultdict(list), defaultdict(set)
    for addr, i in infos.items():
        ip = addr.rsplit(":", 1)[0]
        by_ip[ip].append(i); ips_of_name[i["name"].strip()].add(ip)
    out = {}
    for ip, lst in by_ip.items():
        n = len(lst)
        full = sum(i["max_players"] > 0 and i["players"] >= i["max_players"] for i in lst)
        cloned = sum(len(ips_of_name[i["name"].strip()]) > 1 for i in lst)
        humans = sum(max(i["players"] - i["bots"], 0) for i in lst) / n
        if n >= IP_FULL_MIN and full * 5 >= n * 4:
            out[ip] = "ip-all-full"
        elif n >= IP_CLONE_MIN and cloned * 2 >= n:
            out[ip] = "ip-cloned-names"
        elif n >= IP_CROWD_MIN and humans >= IP_CROWD_AVG:
            out[ip] = "ip-crowded"
    return out

# --------------------------------------------------------------- A2S_INFO
A2S_INFO = b"\xff\xff\xff\xffTSource Engine Query\x00"

def _cstr(b, i):
    j = b.index(b"\x00", i)
    return b[i:j].decode("utf-8", "replace"), j + 1

def parse_info(p):
    """Source-style 'I' reply (HLDS answers this) or old GoldSrc 'm' reply."""
    t, i = p[4:5], 5
    if t == b"I":
        i += 1
        name, i = _cstr(p, i); mp, i = _cstr(p, i); gd, i = _cstr(p, i); _, i = _cstr(p, i)
        i += 2
        players, maxp, bots = p[i], p[i + 1], p[i + 2]
    elif t == b"m":
        _, i = _cstr(p, i)
        name, i = _cstr(p, i); mp, i = _cstr(p, i); gd, i = _cstr(p, i); _, i = _cstr(p, i)
        players, maxp = p[i], p[i + 1]; bots = p[i + 9] if len(p) > i + 9 else 0
    else:
        return None
    return {"name": name, "map": mp, "gamedir": gd, "players": players, "max_players": maxp, "bots": bots}

def probe_all(addrs, timeout=2.5, tries=2, rate=400):
    """Query every address once per try; follow A2S challenges ('A' replies)."""
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setblocking(False)
    result, pending = {}, set(addrs)
    def target(a):
        h, p = a.rsplit(":", 1); return (h, int(p))
    for _ in range(tries):
        todo = list(pending)
        for k, a in enumerate(todo):
            try: sock.sendto(A2S_INFO, target(a))
            except OSError: pending.discard(a)
            if k % rate == rate - 1:
                _drain(sock, result, pending, 0.05)
        _drain(sock, result, pending, timeout)
        if not pending:
            break
    return result

def _drain(sock, result, pending, wait):
    end = time.time() + wait
    while True:
        left = end - time.time()
        if left <= 0 or not select.select([sock], [], [], left)[0]:
            return
        try: p, (h, port) = sock.recvfrom(2048)
        except OSError: continue
        a = f"{h}:{port}"
        if a not in pending or len(p) < 5 or p[:4] != b"\xff\xff\xff\xff":
            continue
        if p[4:5] == b"A" and len(p) >= 9:   # challenge: ask again with it
            sock.sendto(A2S_INFO + p[5:9], (h, port)); continue
        try: info = parse_info(p)
        except (ValueError, IndexError): info = None
        if info:
            result[a] = info; pending.discard(a)

# --------------------------------------------------------- per-server rules
IP_RE = re.compile(r"(?<![\d.])(\d{1,3}(?:\.\d{1,3}){3})(?![\d.])")

def foreign_ip(name, own_ip):
    for m in IP_RE.findall(name):
        try: ip = ipaddress.IPv4Address(m)
        except ValueError: continue
        if ip.is_global and str(ip) != own_ip:
            return True
    return False

def verdict(addr, info, name_counts, churn, blocklist, ip_farms=None):
    ip = addr.rsplit(":", 1)[0]
    r = [ip_farms[ip]] if ip_farms and ip in ip_farms else []
    if info["max_players"] > ENGINE_MAX_SLOTS: r.append("slots>32")
    if info["max_players"] == 0 or info["players"] > ENGINE_MAX_SLOTS: r.append("players-impossible")
    if not info["name"].strip(): r.append("empty-name")
    if not info["map"].strip(): r.append("empty-map")
    if info["gamedir"].lower() != "cstrike": r.append("gamedir")
    if foreign_ip(info["name"], ip): r.append("redirect-hint")
    if info["max_players"] and info["bots"] >= info["max_players"]: r.append("all-bots")
    if name_counts.get(info["name"].strip(), 0) >= REPEATED_NAME: r.append("repeated-name")
    if churn.get(addr, 0) >= CHURN_LIMIT: r.append("name-churn")
    if addr in blocklist or ip in blocklist: r.append("blocklist")
    return r

def _norm(name):  # ignore clocks, counters and colour codes when tracking identity
    return re.sub(r"[\d\W_]+", "", name.lower())

# ------------------------------------------------------------------- main
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="site")
    ap.add_argument("--state", default="state.json")
    ap.add_argument("--blocklist", default="blocklist.txt")
    ap.add_argument("--allowlist", default="allowlist.txt")
    a = ap.parse_args()
    key = os.environ.get("STEAM_WEB_API_KEY") or sys.exit("STEAM_WEB_API_KEY missing")
    state = json.load(open(a.state)) if os.path.exists(a.state) else {}
    state.setdefault("names", {}); state.setdefault("churn", {})
    now = time.time()
    farm_db = state.get("farm_db") or {ip: [0, now] for ip in state.get("farms", [])}
    farm_db = {ip: v for ip, v in farm_db.items() if now - v[1] < FARM_TTL}
    readlist = lambda f: {l.split("#")[0].strip() for l in open(f)} - {""} if os.path.exists(f) else set()
    blocklist, allowlist = readlist(a.blocklist), readlist(a.allowlist)

    rows = fetch_listing(key, farm_db)
    farms = farm_ips(rows) | set(farm_db)
    # names repeated outside the farms only: farms clone real servers' names,
    # which must not get the real server banned
    name_counts = Counter((r.get("name") or "").strip() for r in rows
                          if r["addr"].rsplit(":", 1)[0] not in farms)
    cand = [r["addr"] for r in rows if r["addr"].rsplit(":", 1)[0] not in farms
            and r.get("max_players", 0) <= ENGINE_MAX_SLOTS] + sorted(allowlist)
    infos = probe_all(sorted(set(cand)))

    ip_farms = answered_farm_ips({k: v for k, v in infos.items() if k not in allowlist})
    good, banned = [], {}
    for addr, info in sorted(infos.items()):
        old = state["names"].get(addr)
        if old and _norm(old) and _norm(old) != _norm(info["name"]):
            state["churn"][addr] = state["churn"].get(addr, 0) + 1
        state["names"][addr] = info["name"]
        why = [] if addr in allowlist else verdict(addr, info, name_counts, state["churn"], blocklist, ip_farms)
        if why: banned[addr] = why
        else: good.append((addr, info))

    # farms of this run (listing-wide and answered) are excluded from the next requests
    seen_count = Counter(r["addr"].rsplit(":", 1)[0] for r in rows)
    for ip in farms | set(ip_farms):
        size = max(seen_count.get(ip, 0), farm_db.get(ip, [0])[0])
        farm_db[ip] = [size, farm_db[ip][1] if ip in farm_db else now]
    state.pop("farms", None)
    state["farm_db"] = farm_db
    json.dump(state, open(a.state, "w"), indent=0)
    out = os.path.join(a.out, "v1", "servers"); os.makedirs(out, exist_ok=True)
    stamp = time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime())
    with open(os.path.join(out, "cstrike"), "w") as f:
        f.write(f"# cstrike server list (CS:OPS verified)\n# Generated {stamp}\n# Format: <ip|gs> <address>\n\n")
        f.writelines(f"gs {addr}\n" for addr, _ in good)
    json.dump({"generated": stamp, "listed": len(rows), "farm_ips": len(farms), "answered": len(infos), "answered_farm_ips": ip_farms,
               "verified": [dict(addr=k, **v) for k, v in good], "banned": banned},
              open(os.path.join(a.out, "servers.json"), "w"), ensure_ascii=False)
    with open(os.path.join(a.out, "farms.txt"), "w") as f:
        f.writelines(ip + "\n" for ip in sorted(farm_db))
    print(f"listed {len(rows)}, farm IPs {len(farms)}, answered {len(infos)}, verified {len(good)}, banned {len(banned)}", file=sys.stderr)

if __name__ == "__main__":
    main()
