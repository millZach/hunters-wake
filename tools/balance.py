"""Role-swapped practice trials. Each JSON Lines row stands on its own."""
from collections import Counter, defaultdict
import itertools
import math
import statistics

from undertow import Session


def outcome(records):
    counts = Counter(r["role"] for r in records)
    n = len(records)
    return dict(rounds=n, cyborg=counts["cyborg"], alien=counts["alien"], draws=counts["draw"],
                cyborg_share=round(counts["cyborg"] / n, 5),
                seat_wins=[sum(r["winner"] == i for r in records) for i in (0, 1)])


def percentiles(samples, multiplier=1):
    if not samples:
        return None
    ordered = sorted(samples)
    def at(p):
        return round(ordered[math.ceil(p*len(ordered))-1] * multiplier, 3)
    return dict(p10=at(.10), median=round(statistics.median(ordered) * multiplier, 3), p90=at(.90), max=at(1))


def seed_stats(records):
    # The two seats, and the sixteen matchups in matrix mode, share a seed.
    # Treating them as independent trials would overstate precision.
    groups = defaultdict(list)
    for result in records:
        groups[result["seed"]].append(result["role"] == "cyborg")
    k = len(groups)
    if k < 20:
        return None
    # A lane may occur many times on one seed and only once on another.
    # Center on the reported fraction of rounds. Cluster the residuals by
    # seed so repeated matchups do not count as independent observations.
    n = len(records)
    center = sum(map(sum, groups.values())) / n
    residuals = [sum(sample) - center*len(sample) for sample in groups.values()]
    half = 1.96 * math.sqrt(k/(k-1) * sum(x*x for x in residuals)) / n
    if not half:
        return None
    return [round(max(0., center-half), 5), round(min(1., center+half), 5)]


def island_pairs(start, pairs, details, policies, levels, stream, delay, bonds, full_prep):
    # Keep the same seeds across all four pairings and both starting camps.
    # Use the phase event, as the pilots can leave preparation early.
    rosters = list(itertools.product(("kestrel", "rook"), ("mantle", "sail")))
    rows, by_roster, by_tactic = [], defaultdict(list), defaultdict(list)
    with Session(island=True) as session:
        meta = session.request("describe")
        rate = meta["capabilities"]["ticks_per_second"]
        group = dict(map_id=meta["map_id"], content_id=meta["content_id"],
                     first_seed=start, seed_count=pairs, levels=levels, delay_ticks=delay,
                     role_order=["cyborg", "alien"], bond_plans=bonds, full_prep=full_prep, hz=rate)
        if stream:
            stream(kind="start", rounds=pairs*len(rosters)*len(policies)*2, **group)
        trials = itertools.product(range(start, start+pairs), rosters, policies, (False, True))
        for seed, roster, policy, swapped in trials:
            session.reset(seed, swapped=swapped, delay_ticks=delay, roster=roster,
                          tactics=policy[::-1] if swapped else policy,
                          levels=levels[::-1] if swapped else levels,
                          bonds=bonds[::-1] if swapped else bonds, full_prep=full_prep)
            events = []
            for _ in range(4):
                data = session.request("step", ticks=18000, p0={"bot": True}, p1={"bot": True}, until="result")
                events.extend(data["events"])
                state = data["state"]
                if state["phase"] == "result":
                    break
            else:
                raise RuntimeError("Island hunt did not finish within its time limit")
            release = next((e["tick"] for e in events if e.get("phase") == "hunt"), state["tick"])
            winner = state["winner"]
            hunters = state["players"][::-1] if swapped else state["players"]
            plans = tuple(p["policy"] for p in data["pilots"])
            uses = [p["field"] for p in hunters]
            row = dict(seed=seed, roster=roster, swapped=swapped, winner=winner,
                       role=state["players"][winner]["role"] if winner >= 0 else "draw",
                       tactics=plans[::-1] if swapped else plans, reason=state["outcome"],
                       ticks=state["tick"], digest=state["digest"], prepare_s=round(release/rate, 3),
                       hunt_s=round((state["tick"]-release)/rate, 3),
                       recalled=[p["recalled"] for p in hunters],
                       **{k: [field[k] for field in uses] for k in ("crafted", "gathered", "upgraded", "bond", "bears_defeated")})
            rows.append(row)
            by_roster["/".join(roster)].append(row)
            by_tactic["/".join(row["tactics"])].append(row)
            if stream:
                stream(kind="round", **row)

    def stats(items):
        return dict(**outcome(items), cyborg_seed_interval_95=seed_stats(items),
                    upgrades=[sum(r["upgraded"][j] for r in items) for j in range(2)],
                    bonds=[Counter(r["bond"][j] for r in items) for j in range(2)],
                    reasons=Counter(r["reason"] for r in items),
                    hunt_seconds=percentiles([r["hunt_s"] for r in items]))
    result = dict(**group, **stats(rows), pairs=len(rows)//2,
                  scope="Practice bots only. Intervals cluster both camps and all rosters by seed.")
    for key, buckets in (("by_roster", by_roster), ("by_tactic", by_tactic)):
        if stream:
            for name, items in sorted(buckets.items()):
                stream(kind="group", group=key, key=name, **stats(items))
        else:
            result[key] = {name: stats(items) for name, items in sorted(buckets.items())}
    if details:
        result["results"] = rows
    return result


def measure(start, pairs, details=False, matrix=False, cyborg="standard", alien="standard", stream=None, delay_ticks=0,
            spares=("auto", "auto"), island=False, bonds=("auto", "auto"), full_prep=False):
    if not 1 <= pairs <= 10000 or not 0 <= start <= 2**32 - pairs:
        raise ValueError("Use 1..10000 pairs with seeds that fit unsigned 32-bit integers")
    if matrix and pairs > 625:
        raise ValueError("At most 625 seeds across a 16-matchup matrix")
    if not 0 <= delay_ticks <= 24:
        raise ValueError("Use 0..24 ticks of pilot observation delay")
    if island:
        if spares != ("auto", "auto"):
            raise ValueError("Spare cells are a Tide Station rule. Island hunters use field crafting.")
        tactics = ("stalk", "rush", "flank", "ambush")
        policies = list(itertools.product(tactics, repeat=2)) if matrix else [("auto", "auto")]
        return island_pairs(start, pairs, details, policies, (cyborg, alien), stream, delay_ticks, bonds, full_prep)
    if full_prep or bonds != ("auto", "auto"):
        raise ValueError("Bonds and five-minute preparation apply to Wild Island only")
    actions, causes = Counter(), Counter()
    starts = set()
    groups = {name: defaultdict(list) for name in ("by_tactic", "by_lane", "by_route", "by_cyborg", "by_alien", "by_lure", "by_spare")}
    durations, records, built, idle, gaps = [], [], [], [], []
    full_water = quick = flood = ready = second_chances = 0
    first_contacts, first_tags, exchanges, complete = [], [], [], []
    starts_with = Counter()
    breaks = Counter()
    levels = (cyborg, alien)
    both = {"p0": {"bot": True}, "p1": {"bot": True}}
    with Session() as sim:
        description = sim.request("describe")
        caps = description["capabilities"]
        prep, hunt = caps["prepare_ticks"], caps["hunt_ticks"]
        hz = caps["ticks_per_second"]
        tactics = [name for name in caps["practice"]["tactics"] if name != "auto"]
        policies = list(itertools.product(tactics, repeat=2)) if matrix else [("auto", "auto")]
        if stream:
            stream(kind="start", map_id=description["map_id"], content_id=description["content_id"],
                   first_seed=start, seed_count=pairs, rounds=2*len(policies)*pairs, levels=levels, spare_plans=spares,
                   role_order=["cyborg", "alien"], hz=hz, matrix=matrix, delay_ticks=delay_ticks)
        for seed, policy in itertools.product(range(start, start+pairs), policies):
            for swapped in (False, True):
                sim.reset(seed, swapped=swapped, delay_ticks=delay_ticks, tactics=policy[::-1] if swapped else policy,
                          levels=levels[::-1] if swapped else levels, spares=spares[::-1] if swapped else spares)
                opening = sim.request("step", ticks=prep, **both)
                if opening["state"]["phase"] != "hunt":
                    raise RuntimeError("Expected a hunt after preparation")
                players = opening["state"]["players"]
                role_players = players[::-1] if swapped else players
                setup = [e["tick"] for e in opening["events"] if e.get("action") == "shelter"]
                starts_with.update(e["action"] for e in opening["events"] if "action" in e)
                packed = tuple(p["lure_ready"] for p in role_players)
                spare = tuple("seals" if p["seals_fitted"] else "lure" if p["lure_ready"] else "none"
                              for p in role_players)
                loadouts = [e["tick"] for e in opening["events"] if e.get("action") in
                            ("lure_ready", "fit_seals", "shelter")]
                if loadouts:
                    complete.append(max(loadouts)/hz)
                if all(p["shelter"] for p in players):
                    ready += 1
                    if setup:
                        built.append(max(setup)/hz)
                        idle.append(max(0, prep-max(setup))/hz)
                signature = tuple(round(p["feet"][0]) for p in players)
                starts.add(signature)
                route = tuple(tuple(round(x, 2) for x in p["feet"]) for p in role_players)
                coarse = tuple(tuple(round(x/2)*2 for x in point) for point in route)
                distance = math.dist(*route)
                gaps.append(distance)
                policies_used = tuple(p["policy"] for p in opening["pilots"])
                if swapped:
                    policies_used = policies_used[::-1]
                if matrix and policies_used != policy:
                    raise RuntimeError("Practice policy did not follow its role across the swap")
                reply = sim.request("step", ticks=hunt, until="result", **both)
                state = reply["state"]
                if state["phase"] != "result":
                    raise RuntimeError("Round failed to finish")
                elapsed = state.get("hunt_elapsed", state["tick"]-prep) / hz
                durations.append(elapsed)
                quick += elapsed < 5
                flood += state["water"] > 0
                full_water += state["water"] >= .75
                winner = state["winner"]
                role = "draw" if winner < 0 else state["players"][winner]["role"]
                counts = Counter(e["action"] for e in reply["events"] if "action" in e)
                cause = next(e["reason"] for e in reply["events"] if e.get("phase") == "result")
                causes[cause] += 1
                tag_ticks = [e["tick"] for e in reply["events"] if e.get("action") == "tag"]
                contact = [e["tick"] for e in reply["events"] if e.get("action") in ("tag", "tracking", "pulse")]
                if contact:
                    first_contacts.append((contact[0]-prep)/hz)
                if tag_ticks:
                    first_tags.append((tag_ticks[0]-prep)/hz)
                exchanges.extend((b-a)/hz for a, b in zip(tag_ticks, tag_ticks[1:]))
                breaks.update(e["reason"] for e in reply["events"] if e.get("action") == "escaped")
                second_chances += counts["recall"] == 2
                actions.update(counts)
                r = dict(seed=seed, swapped=swapped, winner=winner, role=role, tactics=policies_used,
                         ticks=state["tick"], starts=signature, actions=counts, digest=state["digest"],
                         positions=route, reason=cause, hunt_s=round(elapsed, 3), distance_m=round(distance, 2),
                         shelters=[p["shelter"] for p in role_players], lure_ready=packed, spare=spare,
                         seal_s=[round((caps["role_rules"]["seal_ticks"]-p["seal_ticks"])/hz, 3) if p["seals_fitted"] else 0
                                 for p in (state["players"][::-1] if swapped else state["players"])],
                         tag_s=[round((t-prep)/hz, 3) for t in tag_ticks],
                         setup_s=[round(t/hz, 3) for t in setup], high_tide=state["water"] >= .75)
                records.append(r)
                groups["by_tactic"]["/".join(policies_used)].append(r)
                groups["by_lane"][str(signature[::-1] if swapped else signature)].append(r)
                groups["by_route"][str(coarse)].append(r)
                groups["by_spare"]["/".join(spare)].append(r)
                groups["by_lure"]["/".join("armed" if x else "none" for x in packed)].append(r)
                groups["by_cyborg"][policies_used[0]].append(r)
                groups["by_alien"][policies_used[1]].append(r)
                if stream:
                    stream(kind="round", **r)
    n = len(records)
    summary = dict(map_id=description["map_id"], content_id=description["content_id"],
                   first_seed=start, seed_count=pairs, pairs=n//2, delay_ticks=delay_ticks, **outcome(records),
                   distinct_start_pairs=len(starts), levels=levels, spare_plans=spares, matrix=matrix, both_built=ready,
                   under_five_seconds=quick, wet_floor=flood, high_tide=full_water, actions=actions,
                   reasons=causes, seconds=percentiles(durations), both_built_s=percentiles(built),
                   opening_actions=starts_with, both_recalled=second_chances, track_breaks=breaks,
                   last_build_or_pack_s=percentiles(complete), first_track_pulse_or_tag_s=percentiles(first_contacts),
                   first_tag_s=percentiles(first_tags), between_tags_s=percentiles(exchanges),
                   after_build_s=percentiles(idle), distance_m=percentiles(gaps),
                   cyborg_seed_interval_95=seed_stats(records),
                   scope="Seeded practice pilots. Approximate interval clustered by seed for >=20 seeds with outcome variation. No human estimate.",
                   order="Tactics, levels, positions, shelters, spare plans and uses, seal times, lures and lane groups list cyborg then alien. Starts and wins use seat order. Routes use 2 m bins.")
    if matrix or details or stream:
        for name, buckets in groups.items():
            rows = {key: dict(**outcome(bucket), seed_count=len({r["seed"] for r in bucket}),
                              cyborg_seed_interval_95=seed_stats(bucket))
                    for key, bucket in sorted(buckets.items())}
            if stream:
                for key, row in rows.items():
                    stream(kind="group", group=name, key=key, **row)
            else:
                summary[name] = rows
    if details:
        summary["results"] = records
    return summary
