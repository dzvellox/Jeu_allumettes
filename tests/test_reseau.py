#!/usr/bin/env python3
"""Tests d'integration sur loopback, sans X11. Python 3 standard uniquement."""
import pathlib, queue, re, socket, subprocess, threading, time, uuid
ROOT = pathlib.Path(__file__).resolve().parents[1]
EXE = str(ROOT / 'main.out')
PAT = re.compile(r'STATE tour=(\d+) restantes=(\d+) joueur=(\d+) gagnant=(\d+) pret=(\d+) synchro=(\d+) hash=([0-9a-f]+)')

def ports(n, mode):
    s = [socket.socket(socket.AF_INET, socket.SOCK_STREAM if mode=='tcp' else socket.SOCK_DGRAM) for _ in range(n)]
    try:
        for x in s: x.bind(('127.0.0.1', 0))
        return [x.getsockname()[1] for x in s]
    finally:
        for x in s: x.close()

class Pair:
    def __init__(self, mode, ident, ps, players, matches, session):
        self.id = ident
        cmd = [EXE, '--'+mode, '--headless', '--id', str(ident), '--port', str(ps[ident-1]), '--players', str(players), '--matches', str(matches), '--session', session]
        if mode=='duplex': cmd.append('--tcp')
        for j, p in enumerate(ps, 1):
            if j != ident: cmd += ['--peer', f'{j}@127.0.0.1:{p}']
        self.p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
        self.lines = queue.Queue(); self.log = []; self.state = None
        def read():
            for line in self.p.stdout: self.lines.put(line.strip())
        threading.Thread(target=read, daemon=True).start()
    def update(self):
        while True:
            try: line = self.lines.get_nowait()
            except queue.Empty: break
            self.log.append(line)
            m = PAT.match(line)
            if m: self.state = tuple(map(int,m.groups()[:6])) + (m[7],)
    def send(self,s): self.p.stdin.write(str(s)+'\n'); self.p.stdin.flush()
    def close(self):
        if self.p.poll() is None:
            try: self.send('q'); self.p.wait(timeout=2)
            except (BrokenPipeError, subprocess.TimeoutExpired): self.p.kill(); self.p.wait()
        self.p.stdin.close(); self.p.stdout.close()

def wait(pairs, condition, timeout=7):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        for p in pairs: p.update()
        if condition(): return
        if any(p.p.poll() is not None for p in pairs): break
        time.sleep(.025)
    raise AssertionError('\n'.join(f'J{p.id}: {p.log}' for p in pairs))

def synchronized(pairs, turn, left, winner):
    return all(p.state and p.state[0]==turn and p.state[1]==left and p.state[3]==winner and p.state[5]==1 for p in pairs) and len({p.state[6] for p in pairs})==1

def partie(mode, players, total):
    ps=ports(total,'tcp' if mode=='duplex' else mode); session='test_'+uuid.uuid4().hex[:12]; peers=[]
    if mode=='duplex': ps[1]=ps[0]  # J2 ne doit pas ouvrir de port entrant.
    try:
        peers.append(Pair(mode,1,ps,players,7,session))
        wait(peers,lambda: peers[0].state is not None)
        peers[0].send(1)
        wait(peers,lambda: 'REFUS action locale' in peers[0].log)
        for i in range(2,total+1): peers.append(Pair(mode,i,ps,players,7,session))
        wait(peers,lambda: synchronized(peers,0,7,0))
        peers[-1].send(1)
        wait(peers,lambda: 'REFUS action locale' in peers[-1].log)
        peers[0].send(4)
        wait(peers,lambda: peers[0].log.count('REFUS action locale')>=2)
        left=7
        for turn, take in enumerate([2,3,2],1):
            actor=(turn-1)%players+1
            wait(peers,lambda: peers[actor-1].state[4]==1)
            peers[actor-1].send(take); left-=take
            wait(peers,lambda: synchronized(peers,turn,left,actor if left==0 else 0))
        peers[0].send(1)
        wait(peers,lambda: peers[0].log.count('REFUS action locale')>=3)
        print(f'OK {mode.upper()} : {players} joueurs, {total-players} spectateur(s), victoire J{actor}, hash {peers[0].state[6]}',flush=True)
    finally:
        for p in peers: p.close()

def faux_pair_udp():
    """Le faux pair ignore une confirmation et observe la retransmission du MOVE."""
    ps=ports(2,'udp'); session='test_'+uuid.uuid4().hex[:12]; p=None
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as fake:
        fake.bind(('127.0.0.1',ps[1])); fake.settimeout(.4)
        try:
            p=Pair('udp',1,ps,2,5,session); addr=('127.0.0.1',ps[0])
            def receive(kind,timeout=5):
                end=time.monotonic()+timeout
                while time.monotonic()<end:
                    try: data,_=fake.recvfrom(1024)
                    except socket.timeout: continue
                    f=data.decode().strip().split('|')
                    if f[3]==kind: return f
                raise AssertionError('message absent '+kind)
            init=receive('STATE'); prefix=f'V1|{session}|2|'
            def send(body): fake.sendto((prefix+body+'\n').encode(),addr)
            send('STATE|2|2|5|0|'+init[8]); wait([p],lambda:p.state and p.state[4]==1)
            # Le pair 2 n'a pas le droit de jouer en premier.
            send('MOVE|2|2|5|1|1|5|4|'+init[8]+'|00000000')
            wait([p],lambda:any('coup invalide' in l for l in p.log)); assert p.state[0]==0
            p.send(2); a=receive('MOVE'); b=receive('MOVE'); assert a==b
            send('STATE|2|2|5|1|'+a[12]); wait([p],lambda:p.state and p.state[0]==1 and p.state[5]==1)
            # J2 joue un coup valide, puis le rejoue : pas de double application.
            h=int(a[12],16)
            for x in (2,1,2,2,1,0):  # auteur, prise, tour, restantes, prochain joueur, gagnant
                for k in range(4): h=((h^((x>>(8*k))&255))*16777619)&0xffffffff
            hash2=f'{h:08x}'
            move=f'MOVE|2|2|5|2|1|3|2|{a[12]}|{hash2}'
            send(move); wait([p],lambda:p.state and p.state[0]==2 and p.state[1]==2)
            send(move); send('STATE|2|2|5|2|'+hash2)
            wait([p],lambda:p.state[0]==2 and p.state[1]==2 and p.state[5]==1)
            # Etat contradictoire du pair configure : blocage, sans modification du plateau.
            send('STATE|2|2|5|2|00000000'); wait([p],lambda:any('Divergence' in l for l in p.log)); assert p.state[1]==2
            print('OK UDP : coup distant hors tour refuse, retransmission apres absence ACK, rejeu sans double application, divergence detectee',flush=True)
        finally:
            if p: p.close()

def config_incompatible():
    ps=ports(2,'tcp'); session='test_'+uuid.uuid4().hex[:12]; peers=[]
    try:
        peers=[Pair('tcp',1,ps,2,5,session),Pair('tcp',2,ps,2,6,session)]
        wait(peers,lambda: all(any('Configuration differente' in l for l in p.log) for p in peers))
        assert all(p.state[4]==0 for p in peers)
        print('OK TCP : configurations initiales incompatibles detectees',flush=True)
    finally:
        for p in peers: p.close()

if __name__=='__main__':
    for mode in ('tcp','udp'):
        partie(mode,2,2); partie(mode,3,4)
    partie('duplex',2,2)
    faux_pair_udp(); config_incompatible()
