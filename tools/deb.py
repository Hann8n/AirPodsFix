"""Packs a folder into a .deb. deb.py TREE CONTROL-DIR OUT-DIR"""
import gzip, io, os, sys, tarfile, time
tree, ctl, out = sys.argv[1:4]
when = int(os.environ.get('SOURCE_DATE_EPOCH', time.time()))
def pack(add):
    b = io.BytesIO()
    with gzip.GzipFile(fileobj=b, mode='wb', mtime=when) as z, tarfile.open(fileobj=z, mode='w', format=tarfile.GNU_FORMAT) as t: add(t)
    return b.getvalue()
def item(t, name, data=None, mode=0o644): # everything belongs to root
    i = tarfile.TarInfo(name); i.mtime = when; i.uname, i.gname = 'root', 'wheel'
    if data is None: i.type, i.mode = tarfile.DIRTYPE, 0o755; t.addfile(i)
    else: i.size, i.mode = len(data), mode; t.addfile(i, io.BytesIO(data))
read = lambda p: open(p, 'rb').read()
size = 0
def data(t):
    global size
    item(t, './')
    for d, ds, fs in os.walk(tree):
        ds.sort(); r = os.path.relpath(d, tree)
        if r != '.': item(t, f'./{r}/')
        for f in sorted(fs):
            if f == '.DS_Store': continue
            b = read(f'{d}/{f}'); size += len(b); item(t, './' + os.path.normpath(f'{r}/{f}'), b, 0o755 if os.access(f'{d}/{f}', os.X_OK) else 0o644)
body = pack(data)
control = read(ctl + '/control').decode().replace('SIZE', str(size // 1024))
def meta(t):
    item(t, './'); item(t, './control', control.encode())
    for f in ('preinst', 'postinst', 'prerm'): item(t, './' + f, read(f'{ctl}/{f}'), 0o755)
field = lambda k: next(l[len(k) + 2:] for l in control.split('\n') if l.startswith(k + ': '))
name = f"{field('Package')}_{field('Version')}_iphoneos-arm.deb"
deb = b'!<arch>\n'
for n, b in (('debian-binary', b'2.0\n'), ('control.tar.gz', pack(meta)), ('data.tar.gz', body)):
    deb += b'%-16s%-12d%-6d%-6d%-8s%-10d`\n' % (n.encode(), when, 0, 0, b'100644', len(b)) + b + b'\n' * (len(b) % 2)
os.makedirs(out + '/debs', exist_ok=True); open(f'{out}/debs/{name}', 'wb').write(deb)
print(f'{out}/debs/{name}', len(deb) // 1024, 'KB')
