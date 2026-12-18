"""Windows loopback proba. Clumsy menja samo UDP saobracaj na testnom portu."""
import hashlib
import json
from pathlib import Path
import random
import signal
import socket
import subprocess
import sys
import time
from contextlib import contextmanager

PORT = 19000
ADDRESS = ('127.0.0.1', PORT)
BIN = Path('build/windows/Debug').resolve()
OUT = Path('build/clumsy-results')
OUT.mkdir(parents=True, exist_ok=True)
CLUMSY = Path('build/clumsy/clumsy.exe').resolve()


def log(**fields):
    line = json.dumps(fields, ensure_ascii=True)
    print(line, flush=True)
    with (OUT / 'results.jsonl').open('a', encoding='utf-8') as output:
        print(line, file=output)


def verify_effect(effect, ack):
    """Zaseban niz numerisanih datagrama proverava dejstvo aktivnog filtera."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as src, socket.socket(
            socket.AF_INET, socket.SOCK_DGRAM) as dst:
        src.bind(ADDRESS if ack else ('127.0.0.1', 0))
        dst.bind(('127.0.0.1', 0) if ack else ADDRESS)
        dst.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024 * 1024)
        dst.settimeout(0.6)
        for i in range(400):
            src.sendto(i.to_bytes(4, 'big'), dst.getsockname())
            time.sleep(0.002)
        nums = []
        try:
            while True:
                nums.append(int.from_bytes(dst.recv(4), 'big'))
        except socket.timeout:
            pass
    changes = dict(drop=400-len(set(nums)), duplicate=len(nums)-len(set(nums)),
                   ood=sum(y < x for x, y in zip(nums, nums[1:])))
    log(control=changes, effect=effect, ack=ack)
    if not nums or (effect and not changes[effect]) or (not effect and any(changes.values())):
        raise RuntimeError('Kontrolna proba nije potvrdila zadati efekat')


@contextmanager
def network(effect=None, percent=0, ack=False):
    proc = None
    try:
        if effect:
            field = 'SrcPort' if ack else 'DstPort'
            rule = f'outbound and loopback and udp and udp.{field} == {PORT}'
            log(rule=rule, effect=effect, percent=percent)
            proc = subprocess.Popen([str(CLUMSY), '--filter', rule, '--'+effect, 'on',
                                     '--'+effect+'-outbound', 'on', '--'+effect+'-inbound',
                                     'off', '--'+effect+'-chance', str(percent)], cwd=CLUMSY.parent)
            time.sleep(3)
        verify_effect(effect, ack)
        yield
        if proc and proc.poll() is not None:
            raise RuntimeError('Clumsy je zavrsio pre kraja probe')
    finally:
        if proc and proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=10)


def batch(percent, count=1, size=10485760):
    result = subprocess.run([BIN/'udp_batch.exe', '--count', str(count), '--bytes', str(size),
                             '--window', '8', '--port', str(PORT)], capture_output=True,
                            text=True, timeout=160)
    log(percent=percent, code=result.returncode, stdout=result.stdout, stderr=result.stderr)
    fields = dict(pair.split('=', 1) for pair in result.stdout.split() if '=' in pair)
    if (fields.get('attempted') != str(count) or any(fields.get(k) != '0' for k in
            ('duplicates', 'invalid', 'receiver_error')) or
            (result.returncode and not (size == 10485760 and percent > 0 and result.returncode == 1))):
        raise RuntimeError('Neispravna serija')
    return int(fields['retransmissions'])


def file_transfer():
    data = random.Random(25).randbytes(10485760)
    path = Path('build/file-10MiB.bin')
    path.write_bytes(data)
    folder = Path('build') / ('received-' + str(time.time_ns()))
    folder.mkdir()
    proc = subprocess.Popen([BIN/'receiver.exe', '--port', str(PORT), '--window', '8',
                             '--out', folder], creationflags=subprocess.CREATE_NEW_PROCESS_GROUP,
                            stderr=subprocess.PIPE, text=True)
    try:
        time.sleep(1)
        if proc.poll() is not None:
            raise RuntimeError(proc.stderr.read())
        start = time.monotonic()
        tx = subprocess.run([BIN/'sender.exe', '--port', str(PORT), '--window', '8',
                             '--file', path], capture_output=True, text=True, timeout=150)
        log(sender=tx.returncode, elapsed_s=round(time.monotonic()-start, 3),
            stdout=tx.stdout, stderr=tx.stderr)
        proc.send_signal(signal.CTRL_BREAK_EVENT)
        _, err = proc.communicate(timeout=10)
        files = list(folder.iterdir())
        match = len(files) == 1 and files[0].read_bytes() == data
        log(receiver=proc.returncode, stderr=err, files=len(files), identical=match,
            source_sha256=hashlib.sha256(data).hexdigest())
        if proc.returncode or (files and not match) or (not tx.returncode and not match):
            raise RuntimeError('Greska isporuke ili gasenja')
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()


if __name__ == '__main__':
    case = sys.argv[1]
    if case == 'effects':
        for mode in ('duplicate', 'ood'):
            with network(mode, 10):
                batch(10, 20, 8192)
        with network('drop', 10, True):
            if not batch(10, 100, 64):
                raise RuntimeError('Nema ponavljanja posle gubitka ACK-a')
    elif case == 'file':
        with network('drop', 20):
            file_transfer()
    else:
        rate = 0 if case == 'baseline' else int(case.split('-')[0])
        with network('drop' if rate else None, rate):
            for _ in range(1 if rate else 3):
                batch(rate)
