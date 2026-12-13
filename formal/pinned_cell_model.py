"""Bounded serialized composition of cell migration and generation pins."""
from collections import deque

READY, RETIRING, COLLECTED = range(3)
NONE = -1
# (generation states, ledger pin counts, live, candidate, failed)
INITIAL = ((READY, READY), (1, 0), 0, NONE, False)
MUTANTS = ('missing_candidate_pin', 'leaked_old_pin', 'abort_releases_live',
           'early_collect', 'commit_failed', 'admit_retiring')


def change(pair, index, value):
    return tuple(value if i == index else x for i, x in enumerate(pair))


def edges(state, mutant=''):
    status, pins, live, candidate, failed = state
    for i in range(2):
        if status[i] == READY:
            yield 'retire', (change(status, i, RETIRING), pins, live, candidate, failed)
        if status[i] == RETIRING and (not pins[i] or mutant == 'early_collect'):
            yield 'collect', (change(status, i, COLLECTED), pins, live, candidate, failed)
    if live == NONE:
        return
    if candidate == NONE:
        yield 'destroy', (status, change(pins, live, pins[live] - 1), NONE, NONE, False)
        for i in range(2):
            if status[i] == READY or (mutant == 'admit_retiring' and status[i] == RETIRING):
                new = pins if mutant == 'missing_candidate_pin' else change(pins, i, pins[i] + 1)
                yield 'prepare', (status, new, live, i, False)
    else:
        if not failed:
            yield 'fail', (status, pins, live, candidate, True)
        index = live if mutant == 'abort_releases_live' else candidate
        yield 'abort', (status, change(pins, index, pins[index] - 1), live, NONE, False)
        if not failed or mutant == 'commit_failed':
            new = pins if mutant == 'leaked_old_pin' else change(pins, live, pins[live] - 1)
            yield 'commit', (status, new, candidate, NONE, False)


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def verify(before, action, after):
    status, pins, live, candidate, failed = after
    require(not failed or candidate != NONE, 'failure without candidate')
    require(live != NONE or candidate == NONE, 'candidate without cell')
    for i in range(2):
        require(pins[i] == int(live == i) + int(candidate == i), 'pin conservation')
        require(status[i] != COLLECTED or pins[i] == 0, 'collected pinned generation')
        require(status[i] >= before[0][i], 'retirement monotonicity')
    if action == 'prepare':
        require(before[0][candidate] == READY, 'admitted retired generation')
        require(live == before[2], 'prepare changed live generation')
    if action == 'commit':
        require(not before[4] and live == before[3], 'invalid commit')
    if action == 'abort':
        require(live == before[2], 'abort changed live generation')


def explore(mutant=''):
    seen, queue, count = {INITIAL}, deque([INITIAL]), 0
    while queue:
        before = queue.popleft()
        for action, after in edges(before, mutant):
            verify(before, action, after)
            count += 1
            if after not in seen:
                seen.add(after)
                queue.append(after)
    return len(seen), count


if __name__ == '__main__':
    print('reachable states, transitions:', explore())
    for mutant in MUTANTS:
        try:
            explore(mutant)
        except AssertionError as error:
            print('detected:', mutant, str(error))
        else:
            raise SystemExit('undetected mutation: ' + mutant)
