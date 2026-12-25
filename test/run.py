import glob, os, shutil, subprocess, sys, tempfile, unittest

SPASM, PRG = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
NAME = os.path.basename(PRG)
WORK = tempfile.mkdtemp(prefix='gem')
EMU = os.path.join(WORK, 'emu68')


class App(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp(dir=WORK)
        os.mkdir(os.path.join(self.d, 'CLIPBRD'))
        shutil.copy(PRG, os.path.join(self.d, NAME))

    def put(self, n, s):
        p = os.path.join(self.d, n)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'wb') as f:
            f.write(s if isinstance(s, bytes) else s.replace('\n', '\r\n').encode('latin-1'))

    def get(self, n, how='latin-1'):
        with open(os.path.join(self.d, n), 'rb') as f:
            s = f.read()
        return s.decode(how).replace('\r\n', '\n') if how else s

    def there(self, n):
        return os.path.exists(os.path.join(self.d, n))

    def run_(self, script, *args, multi=True, limit=9000, **env):
        self.put('../s', script)
        e = dict(os.environ, EMU_LONG='1', **{k: str(v) for k, v in env.items()})
        if multi:
            e.update(EMU_MULTI='1', EMU_MINT='1')
        r = subprocess.run([EMU, '-max', str(limit), '-gem', '../s', NAME, *args], cwd=self.d, env=e, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
        out = r.stdout.decode('latin-1')
        for p in glob.glob(os.path.join(self.d, '*.ppm')):
            if os.environ.get('SHOTS'):
                shutil.copy(p, os.path.join(os.environ['SHOTS'], self._testMethodName + '-' + os.path.basename(p)))
            os.remove(p)
        self.assertEqual(r.returncode, 0, out)
        self.assertNotIn('left open', out)
        return out

    MODES = {}, {'EMU_MONO': 1}, {'EMU_FONT': '8x8'}, {'EMU_FONT': '10x20'}


BOOK = '''EDCOUNTS 1
S|\x9c
C|Housing|0|75000
C|Groceries|2|35000
C|Income|12|0
C|Other|13|0
T|20261201|0|72500|0|Rent|
T|20261205|1|4512|0|Tesco|weekly
T|20261220|1|3000|0|Co-op|
T|20261224|2|245000|1|Salary|
T|20261110|1|9999|0|Tesco|
T|20251110|3|100|0|Old one|
'''


class Tests(App):
    def setUp(self):
        super().setUp()
        self.put('ACCOUNTS.EDC', BOOK)

    def rexx(self, *pairs, **more):             # commands with their answers
        s = ''
        for p in pairs:
            c, want = p if isinstance(p, tuple) else (p, None)
            rc = 0
            if c[0] == '!':
                rc, c = 10, c[1:]
            s += 'rexx %d %s\n' % (rc, c) + ('result %s\n' % want if want is not None else '')
        return self.run_(more.get('before', '') + s + more.get('end', 'rexx 0 QUIT\n'), EMU_REXX=1)

    def lines(self, n='ACCOUNTS.EDC'):
        return self.get(n).split('\n')

    def test_look(self):
        for env in (*self.MODES, {'EMU_COLOURS': 256}):
            self.put('ACCOUNTS.EDC', BOOK)
            self.put('THEME.INF', 'Dune 3\r\n' if 'EMU_COLOURS' in env else 'Atari 0\r\n')
            self.run_('expect 2026-12-05\nexpect 4 of 6\nshot a.ppm\nkey ^N\nexpect Return saves\nshot b.ppm\nkey Undo\nkey ^K\nexpect One entry\nshot c.ppm\nkey Undo\n'
                      'key ^P\nexpect Groceries\nshot d.ppm\nkey ^B\nshot e.ppm\nkey ^T\nshot f.ppm\nkey ^Y\nexpect Times\nshot g.ppm\nkey ^Q\n', **env)

    def test_sample(self):                      # the pie of the old program was wrong from 5,965 pounds on
        self.run_('menu File|Try with sample data\nexpect SAMPLE\nkey ^P\nidle\nshot a.ppm\nkey ^T\nidle\nshot b.ppm\nkey ^B\nidle\nshot c.ppm\nkey ^Y\nidle\nshot d.ppm\nkey ^Q\n')
        self.assertEqual(self.lines(), BOOK.split('\n'))         # the real ones stay as they were
        self.assertGreater(len(self.lines('SAMPLE.EDC')), 200)

    def test_new(self):                         # Tesco was groceries the last time; the window stays for the next one
        self.run_('key ^N\ntype Tes\nexpect Groceries\ntype co\nkey Tab\ntype 12,5\nkey Return\nexpect Saved: Tesco\ntype Lamp\nkey Tab\ntype x\nkey Return\nexpect not a number\n'
                  'key Esc\ntype 1,234.56\nkey Return\nexpect Saved: Lamp\nkey ^Q\n')
        self.assertEqual(self.lines()[-3:], ['T|20261223|1|1250|0|Tesco|', 'T|20261223|3|123456|0|Lamp|', ''])

    def test_delete(self):
        self.run_('clicktext Co-op\nkey ^D\nexpect 3 of 5\nkey ^Z\nexpect 4 of 6\nclicktext Salary\nkey ^D\nkey ^Q\n')
        s = self.get('ACCOUNTS.EDC')
        self.assertIn('T|20261220|1|3000|0|Co-op|', s)
        self.assertNotIn('Salary', s)

    def test_change(self):
        self.run_('clicktext Co-op\nkey Return\nexpect Change entry\nkey Esc\ntype Lidl\nkey Return\nexpect Saved: Lidl\nkey ^Q\n')
        self.assertIn('T|20261220|1|3000|0|Lidl|', self.get('ACCOUNTS.EDC'))

    def test_categories(self):
        self.run_('key ^K\nclicktext Groceries\nkey Esc\ntype Food\nkey Return\nexpect Food\nclicktext Delete\nexpect goes to Other\nkey Return\nidle\nexpect Other\nkey ^Q\n')
        s = self.get('ACCOUNTS.EDC')
        self.assertNotIn('Food', s)
        self.assertIn('T|20261205|2|4512|0|Tesco|weekly', s)
        self.assertIn('T|20261224|1|245000|1|Salary|', s)

    def test_script(self):
        self.rexx(('COUNT', '=4'), ('TOTAL', '=800.12'), ('TOTAL Groceries', '=75.12'), ('EARNED', '=2450.00'), ('LEFT', '=1649.88'), 'PERIOD all', ('COUNT', '=6'), 'SEARCH tesco', ('LIST', '2026-12-05|Groceries|Tesco|-45.12|weekly'), ('COUNT', '=2'),
                  'EVERYTHING', 'CATEGORY Groceries', ('COUNT', '=3'), '!CATEGORY Boats', 'EVERYTHING', 'PERIOD 2026-11-01 30.11.2026', ('TOTAL', '=99.99'), '!PERIOD never',
                  ('ADD |Tesco|1.99', '=7'), ('GET 7', '=7|2026-12-23|Groceries|Tesco|-1.99|'), ('INCOME 2026-12-01|Gift|50||from Jo', '=8'), ('GET 8', '|Income|Gift|50.00|from Jo'), '!ADD |x|y', '!ADD 31.2.2026|x|1', '!ADD |x|1|Boats',
                  'BUDGET Boats|120', ('CATEGORIES', 'Boats|120.00'), 'DELETE 1', '!DELETE 99', 'SAVE', '!SHOW cake', 'PERIOD all', 'CHART pie C:\\P.GEM', 'CHART months C:\\M.GEM', '!CHART bars C:\\NO\\B.GEM', 'SHOW bars', 'SHOW summary')
        self.assertEqual(self.get('P.GEM', None)[:2], b'\xff\xff')
        self.assertGreater(len(self.get('M.GEM', None)), 400)

    def test_tables(self):
        self.rexx('PERIOD all', 'EXPORT C:\\A.CSV', ('IMPORT C:\\A.CSV', '=0'))
        rows = self.get('A.CSV').split('\n')
        self.assertEqual(rows[0], 'Date,Category,Item,Note,Type,Amount')
        self.assertIn('2026-12-05,"Groceries","Tesco","weekly",Expense,-45.12', rows)
        self.put('B.CSV', 'Date;Description;Paid out;Paid in;Balance\n03/12/2026;"Shop; ""A""";12,50;;1\n04/12/2026;Coffee;2.00;;1\n04/12/2026;Coffee;2.00;;1\n05/12/2026;Pay;;1,000.00;1\nnonsense\n')
        self.rexx(('IMPORT C:\\B.CSV', '=4'), ('GET 7', '=7|2026-12-03|Other|Shop; "A"|-12.50|'), ('GET 10', '|Income|Pay|1000.00|'), ('IMPORT C:\\B.CSV', '=0'))
        self.put('C.CSV', 'a,b\n1,2\n')
        self.rexx('!IMPORT C:\\C.CSV', '!OPEN C:\\C.CSV', '!OPEN C:\\NONE.EDC')

    def test_clicks(self):                      # double clicks lead to the entries
        self.run_('key ^Y\nidle\nclicktext Housing 2\nidle\nexpect 1 of 6\nexpect Rent\nkey Esc\nkey ^A\nkey ^P\nidle\nclicktext Groceries 2\nidle\nexpect 3 of 6\nshot a.ppm\nkey ^Q\n')

    def test_desk(self):                        # the window can be closed, and its icon opens it
        self.run_('close\nidle\nshot a.ppm\nclicktext Accounts 2\nidle\nexpect 4 of 6\nclose\nidle\nclicktext New entry 2\nidle\nexpect Amount\nkey ^Q\n')

    def test_broken(self):                      # nothing is written over a file that is something else
        self.put('ACCOUNTS.EDC', 'my diary\n')
        self.run_('expect can\'t be read\nkey Return\nkey ^N\ntype A\nkey Tab\ntype 1\nkey Return\nkey ^Q\n')
        self.assertEqual(self.get('ACCOUNTS.EDC'), 'my diary\n')
        self.assertIn('|100|0|A|', self.get('NEW.EDC'))

    def test_big(self):                         # sums beyond 32 bits of pennies times a hundred, and many entries
        self.put('ACCOUNTS.EDC', BOOK + ''.join('T|202612%02d|1|1999999|0|Item %d|\n' % (i % 25 + 1, i) for i in range(900)))
        self.run_('expect 904 of 906\nkey ^P\nidle\nshot a.ppm\nkey ^B\nidle\nshot b.ppm\nkey ^Q\n', limit=60000)

    def test_old_tos(self):
        self.run_('expect 4 of 6\nkey ^N\ntype Rent\nkey Tab\ntype 5\nkey Return\nkey ^Q\n', multi=False)
        self.assertIn('T|20261223|0|500|0|Rent|', self.get('ACCOUNTS.EDC'))


if __name__ == '__main__':
    subprocess.run(['cc', '-O2', '-w', '-o', EMU, *glob.glob(SPASM + '/tests/emu/*.c'), '-lm'], check=True)
    names = [a if '.' in a else 'Tests.' + a for a in sys.argv[3:]]
    del sys.argv[1:]
    try:
        r = unittest.TextTestRunner(verbosity=1).run(unittest.defaultTestLoader.loadTestsFromNames(names or ['Tests'], sys.modules['__main__']))
    finally:
        shutil.rmtree(WORK, True)
    sys.exit(not r.wasSuccessful())
