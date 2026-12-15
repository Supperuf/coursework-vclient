#!/usr/bin/env python3
"""Functional checks against a local test server, not the department server."""
import hashlib
import os
import pathlib
import select
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

BIN = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'build/vclient').resolve()
SALT = b'0123456789ABCDEF'
LOGIN = b'demo'
PASSWORD = b'demo-password'


def exact(conn, count):
    data = b''
    while len(data) < count:
        part = conn.recv(count - len(data))
        if not part:
            raise EOFError('unexpected disconnect')
        data += part
    return data


def start_server(mode):
    listener = socket.socket()
    listener.bind(('127.0.0.1', 0))
    listener.listen(1)
    listener.settimeout(4)
    port = listener.getsockname()[1]
    errors = []

    def serve():
        try:
            with listener.accept()[0] as conn:
                conn.settimeout(4)
                login = exact(conn, len(LOGIN))
                if mode == 'login':
                    assert login != LOGIN
                    conn.sendall(b'ERR')
                    return
                assert login == LOGIN
                conn.sendall(SALT[:5]); time.sleep(.02); conn.sendall(SALT[5:])
                received = exact(conn, 40)
                expected = hashlib.sha1(SALT + PASSWORD).hexdigest().upper().encode()
                if mode == 'password':
                    assert received != expected
                    conn.sendall(b'ERR')
                    return
                assert received == expected
                conn.sendall(b'O'); time.sleep(.02); conn.sendall(b'K')
                count, = struct.unpack('=I', exact(conn, 4))
                assert count == 2
                for idx in range(count):
                    n, = struct.unpack('=I', exact(conn, 4))
                    values = struct.unpack('=' + str(n) + 'd', exact(conn, 8*n))
                    assert values == ((1.5, 2.5), (-2.0, 7.0))[idx]
                    if idx == 0:
                        # The client must wait for the first result before sending the next vector.
                        assert not select.select([conn], [], [], .08)[0], 'next vector sent too early'
                    data = struct.pack('=d', sum(values))
                    conn.sendall(data[:3])
                    if mode == 'partial':
                        return
                    time.sleep(.01); conn.sendall(data[3:])
        except Exception as e:
            errors.append(repr(e))
        finally:
            listener.close()

    thread = threading.Thread(target=serve, daemon=True)
    thread.start()
    return port, thread, errors


def main():
    passed = 0
    def check(title, p, ret, message):
        nonlocal passed
        assert p.returncode == ret, (title, p.returncode, p.stdout, p.stderr)
        assert message in p.stdout + p.stderr, (title, p.stdout, p.stderr)
        print(f'[PASS] {title}: exit={p.returncode}; {(p.stdout or p.stderr).splitlines()[0]}')
        passed += 1
    with tempfile.TemporaryDirectory(prefix='vclient-test-') as name:
        d = pathlib.Path(name)
        inp = d/'input.txt'; inp.write_text('2\n2 1.5 2.5\n2 -2 7\n')
        cfg = d/'vclient.conf'; cfg.write_text('demo:demo-password\n')
        out = d/'output.txt'
        def run(*args, env=None):
            return subprocess.run([str(BIN), *map(str,args)], cwd=d, capture_output=True, text=True, timeout=7, env=env)
        def args(port, conf=cfg, target=out, source=inp):
            return ['-a','127.0.0.1','-p',port,'-i',source,'-o',target,'-c',conf]
        check('Справка без параметров', run(), 0, 'Использование')
        check('Справка -h', run('-h'), 0, 'Использование')
        check('Неверный порт', run(*args('abc')), 1, 'неверный порт')
        check('Неизвестный параметр', run('-unknown'), 1, 'неизвестный')
        check('Отсутствие входного файла', run(*args(33333, source=d/'missing.txt')), 1, 'не удалось открыть файл')
        check('Отсутствие конфигурации', run(*args(33333, conf=d/'missing.conf')), 1, 'конфигурационный файл')
        with socket.socket() as blocked:
            blocked.bind(('127.0.0.1', 0))
            check('Отказ в подключении', run(*args(blocked.getsockname()[1])), 1, 'ошибка подключения')
        for mode, title, ret, text in [('success','Успешный сеанс',0,'Успешно'),('login','Неверный логин',1,'ошибка идентификации'),('password','Неверный пароль',1,'ошибка аутентификации'),('partial','Разрыв при получении результата',1,'ошибка приема'),('write','Недоступный выходной файл',1,'не удалось открыть файл')]:
            cfg.write_text(('fail' if mode=='login' else 'demo')+':'+('bad-password' if mode=='password' else 'demo-password')+'\n')
            port, thread, errors = start_server(mode)
            result = run(*args(port, target=d/'absent'/'output.txt' if mode=='write' else out))
            thread.join(5)
            assert not thread.is_alive() and not errors, (title, errors)
            check(title, result, ret, text)
            if mode=='success':
                data=out.read_text(); assert len(data.splitlines())==1 and data.split()==['2','4','5'], data
                print('       output.txt:', data.strip())
        (d/'.config').mkdir(); (d/'.config/vclient.conf').write_text('demo:demo-password\n')
        port, thread, errors = start_server('success')
        result=run('-a','127.0.0.1','-p',port,'-i',inp,'-o',out,env={**os.environ,'HOME':str(d)})
        thread.join(5); assert not thread.is_alive() and not errors, errors
        check('Конфигурация по умолчанию',result,0,'Успешно')
    print(f'Функциональные тесты: {passed} пройдено')

if __name__ == '__main__':
    main()
