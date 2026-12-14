"""Selected v5 development acquisition: G8e/RPTR over frozen G2C timing.

Offline only. Two evidence channels: accepted timing and uncertain occupancy.
Never pass probabilistic turns into the existing per-arc timing learner.
"""
from dataclasses import dataclass
from collections import Counter
import math
import struct
import evaluate_navigation as ev
import evaluate_kinematic as ek
import kinematic_recovery as kr
import probabilistic_recovery as pr

SELECTED = 'G8e'
LIMITS = pr.BASE
TIMING = 'G2C'


@dataclass
class TurnEvidence:
    # Graph identity is retained in memory to avoid cross-region arc collisions.
    pack: object
    elapsed_ms: int
    status: str
    weights: dict
    occupancy: dict
    start: object = None
    end: object = None


@dataclass
class SessionEvidence:
    timing: list
    turns: list


def recover_turn(topology, a, b, prev=None, following=None):
    """Frozen base-budget RPTR; fail closed on incomplete/invalid search.

    Weights are conditional on enumerated feasible paths, not calibrated.
    The gap duration is aggregate evidence only; never allocate arc times.
    """
    search = pr.enumerate_paths(topology, a, b, LIMITS, True, True)
    if search.status != 'complete':
        return search.status, {}
    try:
        found = {p: pr.features(topology, p, d, a, b)
                 for p, d in search.paths.items()}
        m = kr.motion(a, b, prev, following)
        w = pr.assign(SELECTED, found, None, m)
    except (ValueError, OSError, ZeroDivisionError, struct.error, KeyError, IndexError):
        return 'invalid_features', {}
    if not w:
        return 'no_assignment', {}
    if any(not math.isfinite(v) or v < 0 for v in w.values()) or not math.isclose(sum(w.values()), 1., abs_tol=1e-12):
        return 'invalid_weights', {}
    return 'assigned', w


def acquire_session(samples, packs, counts=None, *, strict_cache=None, topologies=None):
    """Main offline development entry point for P2 and subsequent research.

    Same-road timing is unchanged G2C; turn evidence is kept separately,
    one distribution per eligible transition gap. No writes or model updates.
    """
    if counts is None:
        counts = Counter()
    if topologies is None:
        topologies = {}
    if strict_cache is None:
        strict_cache = ek.strict_matches(samples, packs)
    turns = []

    def observe(pack, a, b, prev, following):
        if pack not in topologies:
            topologies[pack] = pr.Topology(pack)
        status, weights = recover_turn(topologies[pack], a, b, prev, following)
        counts['g8e_turn_' + status] += 1
        if weights:
            counts['g8e_turn_ambiguous'] += len(weights) > 1
        turns.append(TurnEvidence(pack, b.ms-a.ms, status, weights, pr.occupancy(weights), a, b))

    timing = ev.acquire(samples, packs, counts, continuity=True, recover_gaps=True,
                        strict_cache=strict_cache, turn_observer=observe)
    return SessionEvidence(timing, turns)
