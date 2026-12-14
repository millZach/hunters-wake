"""Paired, seed-replayable practice trials. No graphics, sockets or real time."""
from collections import Counter, defaultdict
import itertools
import math
import statistics

from undertow import Session


def outcome(records):
    counts = Counter(r["role"] for r in records)
    return dict(rounds=len(records), cyborg=counts["cyborg"], alien=counts["alien"],
                draws=counts["draw"], seat_wins=[sum(r["winner"] == i for r in records) for i in (0, 1)])


def measure(start, pairs, details=False, matrix=False, cyborg="standard", alien="standard"):
    if not 1 <= pairs <= 10000 or not 0 <= start <= 2**32 - pairs:
        raise ValueError("Use 1..10000 pairs with seeds that fit unsigned 32-bit integers")
    if matrix and pairs > 625:
        raise ValueError("At most 625 seeds across a 16-matchup matrix")
    actions = Counter()
    starts = set()
    by_policy = defaultdict(list)
    by_lane = defaultdict(list)
    durations = []
    records = []
    full_water = quick = flood = ready = 0
    both = {"p0": {"bot": True}, "p1": {"bot": True}}
    with Session() as sim:
        description = sim.request("describe")
        caps = description["capabilities"]
        prep, hunt = caps["prepare_ticks"], caps["hunt_ticks"]
        hz = caps["ticks_per_second"]
        tactics = [name for name in caps["practice"]["tactics"] if name != "auto"]
        policies = list(itertools.product(tactics, repeat=2)) if matrix else [("auto", "auto")]
        for seed, policy in itertools.product(range(start, start+pairs), policies):
            for swapped in (False, True):
                levels = (cyborg, alien)
                sim.reset(seed, swapped=swapped, tactics=policy[::-1] if swapped else policy,
                          levels=levels[::-1] if swapped else levels)
                opening = sim.request("step", ticks=prep, **both)
                if opening["state"]["phase"] != "hunt":
                    raise RuntimeError("Unexpected preparation duration")
                players = opening["state"]["players"]
                ready += all(p["shelter"] for p in players)
                signature = tuple(round(p["feet"][0]) for p in players)
                starts.add(signature)
                policies_used = tuple(p["policy"] for p in opening["pilots"])
                if swapped:
                    policies_used = policies_used[::-1]
                if matrix and policies_used != policy:
                    raise RuntimeError("Practice policy did not follow its role across the swap")
                reply = sim.request("step", ticks=hunt, until="result", **both)
                state = reply["state"]
                if state["phase"] != "result":
                    raise RuntimeError("Round failed to finish")
                elapsed = (state["tick"] - prep) / hz
                durations.append(elapsed)
                quick += elapsed < 5
                flood += state["water"] > 0
                full_water += state["water"] >= .75
                winner = state["winner"]
                role = "draw" if winner < 0 else state["players"][winner]["role"]
                counts = Counter(e["action"] for e in reply["events"] if "action" in e)
                actions.update(counts)
                r = dict(seed=seed, swapped=swapped, winner=winner, role=role, tactics=policies_used,
                         ticks=state["tick"], starts=signature, actions=counts, digest=state["digest"])
                records.append(r)
                by_policy["/".join(policies_used)].append(r)
                by_lane[str(signature[::-1] if swapped else signature)].append(r)
    durations.sort()
    n = len(records)
    def percentile(p):
        return round(durations[math.ceil(p*n)-1], 3)
    def grouped(buckets):
        return {key: outcome(bucket) for key, bucket in sorted(buckets.items())}
    summary = dict(map_id=description["map_id"], first_seed=start, seed_count=pairs,
                   pairs=n//2, **outcome(records), distinct_start_pairs=len(starts),
                   levels=[cyborg, alien], matrix=matrix, both_built=ready, under_five_seconds=quick,
                   wet_floor=flood, high_tide=full_water, actions=actions,
                   seconds=dict(p10=percentile(.10), median=round(statistics.median(durations), 3),
                                p90=percentile(.90), max=round(durations[-1], 3)),
                   scope="Seeded practice pilots with roles exchanged. No human skill estimate.",
                   order="Tactics, levels and grouped starting X coordinates are cyborg then alien. Seat wins use seat order.")
    if matrix or details:
        summary["by_tactic"] = grouped(by_policy)
        summary["by_lane"] = grouped(by_lane)
    if details:
        summary["results"] = records
    return summary
