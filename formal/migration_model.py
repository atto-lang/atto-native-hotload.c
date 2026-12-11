"""Finite-state reference for a serialized quiescent actor migration."""
from collections import deque

# live=(generation,schema,value), candidate=(generation,schema,value,failed)
INITIAL = ((1, 1, 0), 0, 0, None)
LIMIT = 3


def transitions(state, mutant=None):
    live, revision, serial, candidate = state
    if candidate is None:
        for value in (0, 1):
            yield 'live_write', (live[:2] + (value,), revision, serial, None)
        if revision < LIMIT and serial < LIMIT:
            for g in (1, 2):
                yield 'prepare', (live, revision, serial + 1, (g, g, live[2], False))
    else:
        g, schema, value, failed = candidate
        if not failed:
            for v in (0, 1):
                yield 'candidate_write', (live, revision, serial, (g, schema, v, False))
            yield 'candidate_fail', (live, revision, serial, (g, schema, value, True))
        if not failed or mutant == 'commit_failed':
            target = (g, schema if mutant != 'torn_schema' else live[1], value)
            yield 'commit', (target, revision + 1, serial, None)
        yield 'abort', ((g, schema, value) if mutant == 'abort_publishes' else live,
                        revision, serial, None)
        if mutant == 'write_while_frozen':
            yield 'live_write', (live[:2] + (1 - live[2],), revision, serial, candidate)
    # Stale/foreign tickets and stale prepare must be no-ops.
    yield 'rejected', state


def check(before, action, after):
    live, rev, serial, candidate = before
    new, nr, ns, nc = after
    assert new[0] == new[1], 'torn generation/schema'
    assert 0 <= nr <= ns <= LIMIT, 'revision/serial bounds'
    if action == 'commit':
        assert candidate and not candidate[3], 'failed candidate committed'
        assert new == candidate[:3] and nr == rev + 1 and nc is None and ns == serial
    elif action == 'live_write':
        assert candidate is None, 'write while frozen'
        assert new[:2] == live[:2] and nr == rev and ns == serial and nc is None
    else:
        assert new == live and nr == rev, 'noncommit changed live state'
        if action == 'prepare':
            assert candidate is None and nc and nc[2] == live[2] and ns == serial + 1
        elif action == 'abort':
            assert nc is None and ns == serial
        elif action == 'rejected':
            assert after == before
        else:
            assert candidate and nc and nc[:2] == candidate[:2] and ns == serial
            assert not candidate[3]
            if action == 'candidate_fail':
                assert nc[3] and nc[2] == candidate[2]
            else:
                assert not nc[3]


def explore(mutant=None):
    seen = {INITIAL}
    queue = deque([INITIAL])
    edges = 0
    while queue:
        state = queue.popleft()
        for action, target in transitions(state, mutant):
            check(state, action, target)
            edges += 1
            if target not in seen:
                seen.add(target)
                queue.append(target)
    return len(seen), edges


if __name__ == '__main__':
    if not __debug__:
        raise SystemExit('assertions must be enabled')
    print('migration model states, edges:', explore())
    for mutant in ('commit_failed', 'torn_schema', 'abort_publishes', 'write_while_frozen'):
        try:
            explore(mutant)
        except AssertionError as error:
            print('mutation detected:', mutant, str(error))
        else:
            raise SystemExit('undetected mutation: ' + mutant)
