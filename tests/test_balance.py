"""D-195: the game's balance table (src/game/balance.h) holds the numbers of docs/research/BALANCE.md section C.

The report's table is read row by row. For every number of the game's table the classic column is taken from the cell
"Original and today" and the rebalanced column from the cell "Proposal": a number the cell states, or the meaning of the
words it uses ("never", "for ever": 0). Every row of the report has its numbers in the table (but the first 173's place,
which is a bug repair in both columns, in act_173.h), every number of the table has its row, and the events read every
one. A 60th of a second is a tick. Host only.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'src'
REPORT = (ROOT / 'docs/research/BALANCE.md').read_text(encoding='utf-8')
HEADER = (SRC / 'game/balance.h').read_text(encoding='utf-8')
NUM = r'(\d+(?:\.\d+)?)'


def table():
    """{name: (type, classic, rebalanced)} of GAME_BALANCE_TABLE."""
    rows = re.findall(r'X\((float|int),\s+(\w+),\s+([\d.]+)f?,\s+([\d.]+)f?\)', HEADER)
    out = {name: (kind, float(a), float(b)) for kind, name, a, b in rows}
    assert len(out) == len(rows), 'a name twice'
    return out


def report_rows():
    """{(encounter, what): (original cell, proposal cell)} of section C."""
    section = REPORT[REPORT.index('## C. Proposed numbers'):REPORT.index('### Everything that was tried')]
    out = {}
    for line in section.splitlines():
        cells = [c.strip() for c in line.split('|')[1:-1]]
        if len(cells) == 6 and cells[0].startswith('`'):
            out[(cells[0], cells[1])] = (cells[2], cells[3])
    return out


def words(phrase, value=0.0):
    """The cell says `phrase`, which means `value`."""
    return ('words', phrase, value)


def said(pattern, scale=1.0):
    """The cell states the number: the one group of `pattern`, times `scale`."""
    return ('number', pattern, scale)


# (the start of the encounter cell, the start of the "what" cell): [(field, original cell, proposal cell)]
ROWS = {
    ('`173`', 'rush distance'): [('rushDistance173', said('^' + NUM), said('^' + NUM))],
    ('`LIGHTS`', 'where it appears'): [('lightsFarEnd', words('always at `EndX`'), said('closer than ' + NUM + ' units'))],
    ('`RUN`', 'where it appears'): [('runFarEnd', words('always at `EndX`'), words('as `LIGHTS`', 3.6)),
                                    ('runSpeed', said('; ' + NUM + '$'), said('; ' + NUM + r' \('))],
    ('`RUN_2`', 'speed'): [('run2Speed', said('^' + NUM + '$'), said('^' + NUM + '$'))],
    ('`RUN_3`', 'speed'): [('run3Speed', said('^' + NUM + '$'), said('^' + NUM + '$'))],
    ('`RUN_4`', 'start'): [('run4Start', said('^' + NUM + ' units'), said('^' + NUM + ' units')),
                           ('run4Speed', said('; ' + NUM + '$'), said('; ' + NUM + '$'))],
    ('`TRICK1`, `TRICK2`', 'place'): [('trickStart', said('^' + NUM), said('^' + NUM)),
                                      ('trickStay', words('for ever'), said('; ' + NUM + ' ticks'))],
    ('`WAIT`', 'ticks before'): [('waitMoveAt', said('^' + NUM), said('^' + NUM)),
                                 ('waitSpeed', said('; ' + NUM + ';'), said('; ' + NUM + ';')),
                                 ('waitGiveUp', words('never'), said('after ' + NUM + ' ticks'))],
    ('`MENTAL_TRAP`', 'stares'): [('mentalTrapStare', words('no;'), said('^' + NUM + ' ticks')),
                                  ('mentalTrapSpeed', said('; ' + NUM + ';'), said('; ' + NUM + ';')),
                                  ('mentalTrapGiveUp', words('never'), said('after ' + NUM + ' ticks'))],
    ('`TRANSITION`', 'head start'): [('transitionHeadStart', words('ends when you leave its sight'),
                                      said('^always ' + NUM + ' ticks')),
                                     ('transitionSpeed', said('; ' + NUM + ';'), said('; ' + NUM + ';')),
                                     ('transitionGiveUp', words('never'), said('after ' + NUM + ' ticks'))],
    ('`BIGSTAIRSROOM`', 'hunts for'): [('bigStairsHunt', said('^' + NUM + ' ticks'), said('^' + NUM + ' ticks'))],
    ('`173_2`', 'rush distance'): [('rushDistance173_2', said('^' + NUM + '$'), said('^' + NUM + '$'))],
    ('`ATTENTION`', 'gives up'): [('attentionStay', words('never'), said('^' + NUM + ' ticks'))],
    ('`GORIGHT`', 'the pair stays'): [('goRightStay', words('for ever'), said('^' + NUM + ' ticks')),
                                      ('goRightSpeed', said('; ' + NUM + '$'), said('; ' + NUM + '$'))],
    ('`HALLWAYTRAP`', 'speed'): [('hallwayTrapSpeed', said('^' + NUM + ';'), said('^' + NUM + ';')),
                                 ('hallwayTrapEnd', said('; ' + NUM + ' ticks'), said('; ' + NUM + ' ticks'))],
    ('`ILLUSIONS`, `ILLUSIONS_2`', 'speed'): [('illusionSpeed', said('^' + NUM + ';'), said('^' + NUM + ';')),
                                              ('illusionKill', said('; ' + NUM + '$'), said('; ' + NUM + '$'))],
    ('`TRICK3`', 'place'): [('trick3Z', said('^z ' + NUM), said('^z ' + NUM)),
                            ('trick3End', said('; ' + NUM + ' ticks'), said('; ' + NUM + ' ticks'))],
    ('`ENDING`', 'the 173'): [('ending173Speed', said('^' + NUM + ';'), said('^' + NUM + ';')),
                              ('ending173Stops', words('keeps running'), words('stops', 1.0)),
                              ('ending173Rush', said('; ' + NUM + '$'), said('; ' + NUM + '$'))],
    # "20 s down" is one step a tick (1200 ticks), "10 s down" two
    ('`ENDING`', 'the lift'): [('liftDownSteps', words('20 s down', 1.0), words('10 s down', 2.0)),
                               ('liftWait', words('leaves at once'), said('waits up to ' + NUM + ' s', 60.0))],
    ('`ENDING_2`', 'speed'): [('ending2Speed', said('^' + NUM + ';'), said('^' + NUM + ';')),
                              ('ending2Kill', said('; ' + NUM + '$'), said('; ' + NUM + '$'))],
}
REPAIR = ('`173`', 'distance from the wall')


def value(spec, cell):
    kind, pattern, extra = spec
    if kind == 'words':
        assert pattern in cell, (pattern, cell)
        return extra
    found = re.findall(pattern, cell)
    assert len(found) == 1, (pattern, cell, found)
    return float(found[0]) * extra


class BalanceTable(unittest.TestCase):
    def test_every_number_is_the_reports(self):
        rows = report_rows()
        numbers = table()
        used = []
        matched = set()
        for (encounter, what), fields in ROWS.items():
            keys = [k for k in rows if k[0] == encounter and k[1].startswith(what)]
            self.assertEqual(len(keys), 1, (encounter, what, keys))
            matched.add(keys[0])
            original, proposal = rows[keys[0]]
            for name, from_original, from_proposal in fields:
                used.append(name)
                _, classic, rebalanced = numbers[name]
                self.assertAlmostEqual(classic, value(from_original, original), msg=f'{name} classic ({original})')
                self.assertAlmostEqual(rebalanced, value(from_proposal, proposal), msg=f'{name} rebalanced ({proposal})')
        self.assertEqual(sorted(used), sorted(numbers), 'every number of the table has its row, once')
        rest = [k for k in rows if k not in matched]
        self.assertEqual(len(rest), 1, rest)
        self.assertTrue(rest[0][0] == REPAIR[0] and rest[0][1].startswith(REPAIR[1]), rest)
        # "38 numbers and small rules": the table's and the first 173's place
        self.assertEqual(len(numbers) + 1, 38)

    def test_the_first_173s_place_is_the_proposals_in_both_columns(self):
        original, proposal = next(v for k, v in report_rows().items() if k[1].startswith(REPAIR[1]))
        place = value(said('^' + NUM), proposal)
        code = (SRC / 'game/events/act_173.h').read_text(encoding='utf-8')
        self.assertEqual(code.count(f'static_cast<float>(StartX) - {place}f'), 1)
        self.assertEqual(code.count(f'static_cast<float>(StartX) + {place}f'), 1)
        self.assertEqual(value(said('^' + NUM), original), 1.8)

    def test_the_events_read_every_number_and_nothing_else_picks_a_column(self):
        events = ''.join(p.read_text(encoding='utf-8') for p in sorted((SRC / 'game/events').glob('*.h')))
        for name in table():
            self.assertRegex(events, rf's\.balance\.{name}\b', name)
        self.assertNotIn('classicBalance', events)     # no `if (classic)` in the event code (D-015)
        self.assertIn('Balance balance = kClassicBalance;', (SRC / 'game/state.h').read_text(encoding='utf-8'))


if __name__ == '__main__':
    unittest.main()
