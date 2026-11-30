"""按新课堂契约运行一手、吃子、终局和异常收尾。"""
from pathlib import Path
from subprocess import run
import sys

root = Path(__file__).resolve().parents[1]
for case in ('normal', 'human', 'capture', 'lose', 'quit', 'landing', 'drive'):
    run([sys.argv[1], 'tests/fixtures/classroom.toml', case], cwd=root, check=True, timeout=10)
    print(f'{case}: passed')
