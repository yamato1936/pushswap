#!/bin/sh
# Linux/GCC research-side check only; not part of C submission.
set -eu
cd "$(dirname "$0")/../.."
ROOT="$PWD"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
cc -Iinclude -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -no-pie \
    $(find src -name '*.c') tests/sanitizer/alloc_wrap.c \
    -Wl,--wrap=malloc,--wrap=free -o "$TMP/push_swap"
cc -Iinclude -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -no-pie \
    $(find src/parser src/operations -name '*.c') src/core/state.c src/core/output.c \
    bonus/checker_bonus.c tests/sanitizer/alloc_wrap.c \
    -Wl,--wrap=malloc,--wrap=free -o "$TMP/checker"
export PS_SAN_DIR="$TMP"
# Leave leak detection enabled unless the caller explicitly opts out.
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1}"
python3 - <<'PY'
import os,random,subprocess
path=os.environ['PS_SAN_DIR']
rng=random.Random(99)
def call(binary,vals,ops=b'',env=None):
    p=subprocess.run([path+'/'+binary,*vals],input=ops,capture_output=True,env=env,timeout=60)
    assert p.returncode in (0,1) and p.stderr in (b'',b'Error\n'),(binary,p.returncode,p.stderr)
    return p
for n in (1,2,3,5,6,20,100,500):
    a=list(map(str,rng.sample(range(-2**31,2**31),n)))
    p=call('push_swap',a)
    assert p.returncode==0
    assert call('checker',a,p.stdout).stdout==b'OK\n'
for binary in ('push_swap','checker'):
    for i in range(1,16):
        env=dict(os.environ,FAIL_ALLOC=str(i))
        for a in (['5','4','3','2','1'],list(map(str,rng.sample(range(20),20)))):
            p=call(binary,a,env=env)
            if binary=='push_swap' and p.returncode==0:
                assert call('checker',a,p.stdout).stdout==b'OK\n'
print('Sanitizer and allocation-failure smoke tests passed.')
PY
