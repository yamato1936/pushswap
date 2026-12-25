#!/usr/bin/env python3
"""Independent semantic tests; no third-party Python dependency."""
import itertools
import random
import subprocess
import sys
import unittest
from collections import deque
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OPS = ("sa","sb","ss","pa","pb","ra","rb","rr","rra","rrb","rrr")


def run(program, args=(), ops=None):
    return subprocess.run([str(ROOT / program), *map(str,args)], input=ops,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=20)


def step(state, op):
    a,b = map(deque,state)
    if op not in OPS:
        raise ValueError(op)
    if op in ("sa","ss") and len(a)>1:
        a[0],a[1]=a[1],a[0]
    if op in ("sb","ss") and len(b)>1:
        b[0],b[1]=b[1],b[0]
    if op=="pa" and b:
        a.appendleft(b.popleft())
    if op=="pb" and a:
        b.appendleft(a.popleft())
    if op in ("ra","rr"):
        a.rotate(-1)
    if op in ("rb","rr"):
        b.rotate(-1)
    if op in ("rra","rrr"):
        a.rotate(1)
    if op in ("rrb","rrr"):
        b.rotate(1)
    return tuple(a),tuple(b)


def exact(n):
    goal=(tuple(range(n)),())
    d={goal:0}
    q=deque([goal])
    while q:
        s=q.popleft()
        for op in OPS:
            t=step(s,op)
            if t not in d:
                d[t]=d[s]+1
                q.append(t)
    return d


def verify(values, output):
    s=(tuple(values),())
    assert output==b"" or output.endswith(b"\n")
    for op in output.decode().splitlines():
        s=step(s,op)
    assert s==(tuple(sorted(values)),()),(values,s)
    return len(output.splitlines())


class PushSwapTest(unittest.TestCase):
    def test_identity(self):
        for n in (1,2,3,5,10,100,500):
            r=run("push_swap",range(n))
            self.assertEqual((r.returncode,r.stdout,r.stderr),(0,b"",b""))
        for binary in ("push_swap","checker"):
            r=run(binary)
            self.assertEqual((r.returncode,r.stdout,r.stderr),(0,b"",b""))

    def test_invalid_args(self):
        for a in (["foo"],["1","1"],["-0","+0"],["2147483648"],
                  ["-2147483649"],["9"*100],[""],["  "],["+"],["1+2"],
                  ["1","","2"],["3.0"],["1","2","02"],["--1"]):
            for binary in ("push_swap","checker"):
                r=run(binary,a)
                self.assertNotEqual(r.returncode,0)
                self.assertEqual((r.stdout,r.stderr),(b"",b"Error\n"))

    def test_all_small_exact(self):
        for n in range(1,6):
            d=exact(n)
            for values in itertools.permutations(range(n)):
                r=run("push_swap",values)
                self.assertEqual((r.returncode,r.stderr),(0,b""))
                self.assertEqual(verify(values,r.stdout),d[values,()])

    def test_numeric_boundaries(self):
        values=[2147483647,-2147483648,0,-9,2]
        for args in (values,["  +2147483647  -2147483648","\t0 -9 2  "]):
            r=run("push_swap",args)
            self.assertEqual(r.returncode,0)
            verify(values,r.stdout)
            self.assertEqual(run("checker",args,r.stdout).stdout,b"OK\n")

    def test_bonus(self):
        cases=[
            ([0,1,2],b"",b"OK\n"),
            ([0,9,1,8,2],b"pb\nra\npb\nra\nsa\nra\npa\npa\n",b"OK\n"),
            ([0,9,1,8,2,7,3,6,4,5],b"sa\npb\nrrr\n",b"KO\n"),
            ([0,1,2],b"pb\n",b"KO\n"),
            ([0,1,2],b"pa\nsb\nrrb\n",b"OK\n"),
        ]
        for a,ops,want in cases:
            r=run("checker",a,ops)
            self.assertEqual((r.returncode,r.stdout,r.stderr),(0,want,b""))
        for ops in (b"SA\n",b"ra \n",b" ra\n",b"ra",b"\n",b"sa\x00\n",b"rra\r\n",b"spam\n",b"ra\nnope\n"):
            r=run("checker",[0,1,2],ops)
            self.assertNotEqual(r.returncode,0)
            self.assertEqual((r.stdout,r.stderr),(b"",b"Error\n"))

    def test_random_and_edge_cases(self):
        rng=random.Random(43)
        for n in (6,7,20,100,500):
            cases=[list(reversed(range(n))),list(range(n//2,n))+list(range(n//2))]
            cases += [rng.sample(range(-2**31,2**31),n) for _ in range(4)]
            for values in cases:
                r=run("push_swap",values)
                self.assertEqual((r.returncode,r.stderr),(0,b""))
                count=verify(values,r.stdout)
                self.assertEqual(run("checker",values,r.stdout).stdout,b"OK\n")
                if n in (100,500):
                    self.assertLess(count,{100:700,500:5500}[n])

    def test_projection(self):
        # Any primitive edge projects to either a legal edge or identity.
        rng=random.Random(66)
        for n in range(3,11):
            for _ in range(50):
                v=rng.sample(range(n),n);k=rng.randrange(n+1)
                s=(tuple(v[:k]),tuple(v[k:]))
                keep=set(rng.sample(range(n),max(2,n//2)))
                def project(t):
                    return tuple(tuple(x for x in stack if x in keep) for stack in t)
                p=project(s)
                reachable={step(p,o) for o in OPS}|{p}
                for op in OPS:
                    self.assertIn(project(step(s,op)),reachable)


if __name__=="__main__":
    unittest.main(verbosity=2)
