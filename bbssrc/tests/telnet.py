#!/usr/bin/env python3
"""Drive a freshly installed site over Telnet. Usage: telnet.py BUILD_DIR

Everything lives in a temporary site on a free loopback port, so an installed
site in run/ is never touched. Independent sessions run concurrently.
"""
import concurrent.futures
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time

ANSI = re.compile(r'\x1b\[[0-9;]*[A-Za-z]')
SITE = ''
MENU = '主选单 ★'
NAWS = bytes([255, 251, 31, 255, 250, 31, 0, 80, 0, 24, 255, 240])
# Prompts met between the password and the main menu, with their answers.
PROMPTS = [
    (r'(\d+) \+ (\d+) = \?', lambda m: str(int(m[1]) + int(m[2]))),
    (r'Enter nickname', 'Nick\r'), (r'Enter realname', 'Test User\r'),
    (r'Enter home address', '1 Some Street\r'), (r'请输入电子信箱', '\r'),
    (r'请输入你的性别', 'm\r'), (r'生日年份', '1980\r'),
    (r'出生的?月|生日月份', '5\r'), (r'出生的?日|生日日期', '6\r'),
]


class Session:
    def __init__(self, port, source='127.0.0.1'):
        self.sock = socket.create_connection(('127.0.0.1', port), 10, (source, 0))
        self.text = ''
        self.closed = False
        self.wait('请输入帐号')
        self.sock.sendall(NAWS)

    def read(self, idle=0.3, first=5):
        """Return the output up to a pause. The first byte may take longer."""
        data = b''
        self.sock.settimeout(first)
        try:
            while True:
                part = self.sock.recv(65536)
                if not part:
                    self.closed = True
                    break
                data += part
                self.sock.settimeout(idle)
        except socket.timeout:
            pass
        except ConnectionError:
            self.closed = True
        self.text = ANSI.sub('', data.decode('gb18030', 'replace'))
        return self.text

    def wait(self, *wanted, timeout=20):
        seen, end = '', time.monotonic() + timeout
        while time.monotonic() < end:
            seen += self.read(first=1)
            if any(w in seen for w in wanted):
                self.text = seen
                return seen
            if self.closed:
                break
        raise AssertionError(f'expected {wanted}, closed={self.closed}, got:\n{seen[-1500:]}')

    def key(self, keys, *wanted):
        self.sock.sendall(keys.encode('gb18030'))
        return self.wait(*wanted) if wanted else self.read()

    def to_menu(self):
        for _ in range(40):
            if MENU in self.text:
                return self
            answer = '\r'
            for pattern, reply in PROMPTS:
                match = re.search(pattern, self.text)
                if match:
                    answer = reply(match) if callable(reply) else reply
                    break
            self.key(answer)
            assert not self.closed, f'disconnected before the menu:\n{self.text[-1500:]}'
        raise AssertionError(f'no main menu:\n{self.text[-1500:]}')

    def quit(self):
        self.key('g')
        for _ in range(8):
            if self.closed:
                return
            self.key('\r')
        raise AssertionError(f'did not log out:\n{self.text[-1500:]}')


def register(port, name):
    s = Session(port)
    s.key('new\r', '请输入帐号名称')
    s.key(name + '\r', '请设定您的密码')
    s.key('secret1\r', '请再输入一次')
    s.key('secret1\r')
    return s.to_menu()


def login(port, name):
    s = Session(port)
    s.key(name + '\r')
    if name != 'guest':
        assert '请输入密码' in s.text, s.text
        s.key('secret1\r')
    return s.to_menu()


def guest(keys, *wanted):
    def run(port):
        s = login(port, 'guest')
        s.key(keys[0])
        for k in keys[1:-1]:
            s.key(k)
        s.key(keys[-1], *wanted)
        s.sock.close()
    return run


def bad_password(port):
    s = register(port, 'wrongpw')
    s.quit()
    s = Session(port)
    s.key('wrongpw\r', '请输入密码')
    s.key('nonsense\r', '密码输入错误')
    s.sock.close()


def member(port):
    """Register the site owner, post an article, log in again and send mail.

    Ordinary accounts may not post until the owner approves them.
    """
    s = register(port, 'SYSOP')
    s.key('e')
    s.key('\r', '分类讨论区选单')
    s.key('a')
    s.key('\r', '讨论区列表')
    s.key('/')
    s.key('notepad\r')
    s.key('\r')
    if '编号   刊 登 者' not in s.text:
        s.key('\r')
    s.key('\x10', '发表文章于')
    s.key('hello title\r')
    s.key('\r')
    s.key('hello body 你好\r')
    s.key('\x17')                       # Ctrl-W saves the article
    for _ in range(4):
        if 'hello title' in s.text:
            break
        s.key('\r')
    s.sock.close()
    records = open(SITE + '/boards/notepad/.DIR', 'rb').read()
    names = [records[i:i + 80].split(b'\0')[0].decode() for i in range(0, len(records), 256)
             if b'hello title' in records[i + 160:i + 240]]
    assert len(names) == 1, f'article not in the board index: {s.text}'
    with open(f'{SITE}/boards/notepad/{names[0]}', 'rb') as fp:
        assert 'hello body 你好'.encode('gb18030') in fp.read()
    s = login(port, 'SYSOP')
    s.key('m')
    s.key('\r', '书灯絮语')
    s.key('s')
    s.key('\r', '收信人')
    s.key('SYSOP\r')
    s.key('mail title\r')
    s.key('\r')
    s.key('mail body\r')
    s.key('\x17')
    for _ in range(3):
        s.key('\r')
    s.sock.close()
    with open(SITE + '/mail/S/SYSOP/.DIR', 'rb') as fp:
        assert b'mail title' in fp.read(), f'mail not delivered: {s.text}'


def user_names(port):
    """Complete a user name and view that user."""
    register(port, 'friend').sock.close()
    s = login(port, 'friend')
    s.key('t')
    s.key('\r', '谈天说地选单')
    s.key('q')
    s.key('\r', '查询谁')
    s.key('friend\r', 'friend (Nick)')
    s.sock.close()


def abrupt(port):
    """Dropped and garbage connections must not disturb the server."""
    for data in (b'', b'\xff', b'\xff\xfa\x1f', bytes(range(256)) * 4):
        with socket.create_connection(('127.0.0.1', port), 5) as c:
            c.sendall(data)


def guessing(port):
    """Wrong passwords block the guesser's address, not the account's owner."""
    register(port, 'guessed').quit()
    failures = 0
    while failures < 10:
        s = Session(port, '127.0.0.2')
        for _ in range(min(3, 10 - failures)):      # it hangs up after three
            s.key('guessed\r', '请输入密码')
            s.key('nonsense\r', '密码输入错误')
            failures += 1
        s.sock.close()
    s = Session(port, '127.0.0.2')
    s.key('guessed\r', '请输入密码')
    s.key('secret1\r', '密码错误次数过多')
    s = Session(port, '127.0.0.3')
    s.key('guessed\r', '请输入密码')
    s.key('secret1\r')
    s.to_menu().sock.close()


def crowding(port):
    """One address may hold ten sessions and open thirty a minute."""
    def refused():
        with socket.create_connection(('127.0.0.1', port), 5, ('127.0.0.4', 0)) as c:
            return b'Too many connections' in c.recv(4096)
    held = [Session(port, '127.0.0.4') for _ in range(10)]
    assert refused(), 'an eleventh session was accepted'
    Session(port, '127.0.0.5').sock.close()
    for s in held:
        s.sock.close()
    end = time.monotonic() + 20
    while refused():
        assert time.monotonic() < end, 'closed sessions still count'
        time.sleep(0.2)
    for _ in range(40):
        if refused():
            break
        time.sleep(0.1)
    else:
        raise AssertionError('forty connections in a row were accepted')


def closed_registration(port):
    """The NOREGISTER file replaces registration with its contents."""
    path = SITE + '/NOREGISTER'
    with open(path, 'wb') as fp:
        fp.write('本站已停止新用户注册。\n'.encode('gb18030'))
    s = Session(port)
    assert 'guest' in s.text and 'new' not in s.text, s.text
    s.key('new\r', '本站已停止新用户注册')
    assert '请输入帐号名称' not in s.text, s.text
    s.key('\r')
    assert s.closed, s.text
    login(port, 'guest').sock.close()
    os.unlink(path)


TESTS = {
    'guest digest': guest(['\r', '\r'], '老鸟的忠告', '编号'),
    'guest boards': guest(['e', '\r', '\r'], '讨论区列表'),
    'guest new posts': guest(['n', '\r', '\r'], '刊 登 者'),
    'guest users': guest(['u', '\r'], '使用者代号'),
    'guest personal': guest(['p', '\r'], '个人文集'),
    'guest talk': guest(['t', '\r'], '谈天说地选单'),
    'guest logout': lambda port: login(port, 'guest').quit(),
    'bad password': bad_password,
    'register, post, mail': member,
    'query a user': user_names,
    'abrupt disconnects': abrupt,
    'password guessing': guessing,
    'too many connections': crowding,
}


def main():
    global SITE
    build = sys.argv[1]
    root = tempfile.mkdtemp(prefix='nkbbs-test-')
    site, asan = root + '/site', root + '/sanitizer'
    SITE = site
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
    env = dict(os.environ)
    for name in ('ASAN_OPTIONS', 'UBSAN_OPTIONS'):
        env[name] = ':'.join(filter(None, [env.get(name), 'log_path=' + asan]))

    def ctl(action):
        subprocess.run(['sh', 'local.sh', action, site, build, str(port)],
                       check=True, env=env, stdout=subprocess.DEVNULL)

    failed = 0
    ctl('install')
    ctl('start')
    try:
        with concurrent.futures.ThreadPoolExecutor(len(TESTS)) as pool:
            jobs = [(name, pool.submit(fn, port)) for name, fn in TESTS.items()]
            concurrent.futures.wait([job for _, job in jobs])
            # The others register accounts, so this one has to come last.
            jobs.append(('closed registration', pool.submit(closed_registration, port)))
            for name, job in jobs:
                try:
                    job.result()
                    print('ok:', name)
                except Exception as e:
                    failed += 1
                    print(f'FAILED: {name}: {e!r}'.replace('\\n', '\n').replace('\\r', ''))
        ctl('status')
    finally:
        ctl('stop')
    for name in sorted(os.listdir(root)):
        if name.startswith('sanitizer'):
            failed += 1
            with open(os.path.join(root, name), errors='replace') as fp:
                print(fp.read()[:4000])
    if failed:
        sys.exit(f'{failed} failure(s); site kept in {root}')
    shutil.rmtree(root)


if __name__ == '__main__':
    main()
