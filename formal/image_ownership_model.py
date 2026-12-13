"""Finite reference of a serialized image registry (two resources, two pins)."""
from collections import deque

# Resource phase: caller-owned, staged, retired, returned, disposed.
CALLER, STAGED, RETIRED, RETURNED, DISPOSED = range(5)
INITIAL = ((CALLER, CALLER), (0, 0))
MUTANTS = ('early_return', 'admit_retired', 'duplicate_return', 'discard_image')


def replace(values, i, value):
    return tuple(value if j == i else x for j, x in enumerate(values))


def transitions(state, mutant=''):
    phases, pins = state
    for i, phase in enumerate(phases):
        if phase == CALLER:
            yield i, 'stage', (replace(phases, i, STAGED), pins)
        if (phase == STAGED or (mutant == 'admit_retired' and phase == RETIRED)) and sum(pins) < 2:
            yield i, 'pin', (phases, replace(pins, i, pins[i] + 1))
        if pins[i]:
            yield i, 'release', (phases, replace(pins, i, pins[i] - 1))
        if phase == STAGED:
            yield i, 'retire', (replace(phases, i, RETIRED), pins)
        if phase == RETIRED and (not pins[i] or mutant == 'early_return'):
            yield i, 'return', (replace(phases, i, RETURNED), pins)
            if mutant == 'discard_image':
                yield i, 'discard', (replace(phases, i, DISPOSED), pins)
        if phase == RETURNED:
            yield i, 'dispose', (replace(phases, i, DISPOSED), pins)
            if mutant == 'duplicate_return':
                yield i, 'return', state


def require(condition, why):
    if not condition:
        raise AssertionError(why)


def verify(before, i, action, after):
    phases, pins = after
    old_phases, old_pins = before
    require(0 <= sum(pins) <= 2 and min(pins) >= 0, 'pin capacity')
    for phase, count in zip(phases, pins):
        require(not count or phase in (STAGED, RETIRED), 'image returned while pinned')
    require(phases[1-i] == old_phases[1-i] and pins[1-i] == old_pins[1-i], 'foreign image changed')
    if action == 'pin':
        require(old_phases[i] == STAGED and pins[i] == old_pins[i]+1, 'late pin admission')
    if action == 'return':
        require(old_phases[i] == RETIRED and old_pins[i] == 0, 'invalid return')
    if phases[i] == DISPOSED:
        require(old_phases[i] == RETURNED and action == 'dispose', 'unowned disposal')


def explore(mutant=''):
    seen = {INITIAL}
    queue = deque([INITIAL])
    edges = 0
    while queue:
        state = queue.popleft()
        for i, action, target in transitions(state, mutant):
            verify(state, i, action, target)
            edges += 1
            if target not in seen:
                seen.add(target)
                queue.append(target)
    return len(seen), edges


if __name__ == '__main__':
    print('image ownership states, transitions:', explore())
    for mutant in MUTANTS:
        try:
            explore(mutant)
        except AssertionError as error:
            print('mutation detected:', mutant, str(error))
        else:
            raise SystemExit('undetected mutation: ' + mutant)
