"""Finite interleaving model for pin vs retire/collect; no C memory-model claim."""
from collections import deque
from dataclasses import dataclass, replace


@dataclass(frozen=True)
class State:
    owner: int = -1
    reader: int = 0
    writer: int = 0
    retired: bool = False
    pinned: bool = False
    collected: bool = False
    admit: bool = False
    return_image: bool = False


def edges(s, mutant=''):
    if s.reader == 0 and s.owner == -1:
        yield 'reader_lock', replace(s, owner=0, reader=1)
    if s.reader == 1:
        yield 'pin_check', replace(s, reader=2, admit=not s.retired or mutant == 'late_admit',
                                   owner=-1 if mutant == 'early_unlock' else s.owner)
    if s.reader == 2:
        yield 'pin_commit', replace(s, reader=3, pinned=s.admit)
    if s.reader == 3:
        yield 'reader_done', replace(s, reader=4, owner=-1 if s.owner == 0 else s.owner)
    if s.writer == 0 and s.owner == -1:
        yield 'retire_lock', replace(s, owner=1, writer=1)
    if s.writer == 1:
        yield 'retire', replace(s, retired=True, writer=2)
    if s.writer == 2:
        yield 'retire_unlock', replace(s, owner=-1, writer=3)
    if s.writer == 3 and s.owner == -1:
        yield 'collect_lock', replace(s, owner=1, writer=4)
    if s.writer == 4:
        ok = not s.pinned or mutant == 'ignore_pin'
        yield 'collect_check', replace(s, writer=5, return_image=ok)
    if s.writer == 5:
        yield 'collect_commit', replace(s, writer=6, collected=s.return_image)
    if s.writer == 6:
        yield 'writer_done', replace(s, writer=7, owner=-1)


def require(ok, message):
    if not ok:
        raise AssertionError(message)


def verify(s, action, t):
    require(not (t.collected and t.pinned), 'image collected while pinned')
    if action == 'pin_commit' and t.pinned:
        require(not s.retired, 'late admission after retirement')
    if t.reader == 4 and t.writer == 7:
        # Pin first or retirement first: the only two legal linearizations.
        require(t.pinned != t.collected, 'not a legal sequential outcome')
        require(t.retired and t.owner == -1, 'incomplete terminal state')


def explore(mutant=''):
    initial = State()
    seen, pending = {initial}, deque([initial])
    transitions, terminals = 0, 0
    while pending:
        state = pending.popleft()
        successors = list(edges(state, mutant))
        if not successors:
            require(state.reader == 4 and state.writer == 7, 'deadlocked model')
            terminals += 1
        for action, target in successors:
            verify(state, action, target)
            transitions += 1
            if target not in seen:
                seen.add(target)
                pending.append(target)
    return len(seen), transitions, terminals


if __name__ == '__main__':
    print('gate states, transitions, terminals:', explore())
    for mutant in ('early_unlock', 'late_admit', 'ignore_pin'):
        try:
            explore(mutant)
        except AssertionError as error:
            print('detected:', mutant, str(error))
        else:
            raise SystemExit('undetected mutation: ' + mutant)
