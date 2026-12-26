"""Writes minimal armv7 .tbd link stubs for exactly the system symbols our objects use."""
import subprocess, sys, os, glob
out = sys.argv[1]; os.makedirs(out + '/stubs', exist_ok=True)
for f in glob.glob(out + '/stubs/*'): os.remove(f)
def nm(*a): return subprocess.run(['xcrun', 'nm', *a], capture_output=True, text=True).stdout.split('\n')
objs = glob.glob(out + '/*.o')
undef = {l.strip() for l in nm('-ju', *objs) if l.strip() and not l.strip().endswith(':')}
defined = {l.strip() for l in nm('-jU', *objs) if l.strip()}
undef -= defined
F = '/System/Library/Frameworks/%s.framework/%s'
LIB = {'objc': '/usr/lib/libobjc.A.dylib', 'sys': '/usr/lib/libSystem.B.dylib', 'cf': F % (('CoreFoundation',) * 2),
       'fnd': F % (('Foundation',) * 2), 'ui': F % (('UIKit',) * 2), 'cg': F % (('CoreGraphics',) * 2),
       'sec': F % (('Security',) * 2), 'at': F % (('AudioToolbox',) * 2), 'cfn': F % (('CFNetwork',) * 2),
       'qc': F % (('QuartzCore',) * 2), 'sc': F % (('SystemConfiguration',) * 2), 'io': F % (('ImageIO',) * 2)}
CF_CLASSES = 'NSArray NSMutableArray NSDictionary NSMutableDictionary NSData NSMutableData NSDate NSCalendar NSLocale NSTimeZone NSTimer NSRunLoop NSSet NSMutableSet NSURL NSNull NSException NSInvocation NSOrderedSet'.split()
def home(s):
    n = s.lstrip('_')
    for p in ('OBJC_CLASS_$_', 'OBJC_METACLASS_$_', 'OBJC_EHTYPE_$_'):
        if n.startswith(p):
            c = n[len(p):]
            if c == 'NSObject': return 'objc'
            if c in CF_CLASSES: return 'cf'
            if c.startswith('NSURL') : return 'cfn'
            if c.startswith('CA'): return 'qc'
            if c.startswith('UI') or c in ('NSLayoutConstraint', 'NSParagraphStyle'): return 'ui'
            return 'fnd'
    if n.startswith(('objc_', 'class_', 'method_', 'object_', 'sel_')): return 'objc'
    if s in ('___CFConstantStringClassReference', '_kCFAllocatorDefault', '___NSArray0__', '___NSDictionary0__') or n.startswith(('kCFBoolean', 'CFRelease', 'CFRetain', 'CFArray', 'CFDictionary')): return 'cf'
    if n in ('NSRunLoopCommonModes', 'NSDefaultRunLoopMode'): return 'cf'
    if n.startswith('NSURL') : return 'cfn'
    if n in ('NSFontAttributeName', 'NSForegroundColorAttributeName') or n.startswith('UI') : return 'ui'
    if n.startswith('CGImageDestination'): return 'io'
    if n.startswith(('CGRect', 'CGColorSpace', 'CGPoint', 'CGContext', 'CGAffine', 'CGColor', 'CGBitmap', 'CGImage')): return 'cg'
    if n.startswith('SCNetwork'): return 'sc'
    if n.startswith(('Sec', 'kSec')): return 'sec'
    if n.startswith(('CA', 'kCA')): return 'qc'
    if n.startswith('AudioServices'): return 'at'
    if n.startswith('NS') and n != 'NSConcreteGlobalBlock' and n != 'NSConcreteStackBlock' and n != 'NSConcreteMallocBlock': return 'fnd'
    if n[:1].isupper() and not n.startswith(('NSConcrete', 'Block_', 'Unwind_', 'DefaultRune')): sys.exit('stubs.py: which framework is %s in? Add it to home().' % s)
    return 'sys'
# compiler helpers come from libclang_rt, not the system
rt = subprocess.run(['xcrun', 'clang', '-print-resource-dir'], capture_output=True, text=True).stdout.strip() + '/lib/darwin/libclang_rt.ios.a'
helpers = {l.strip() for l in nm('-arch', 'armv7', '-jU', rt) if l.strip()}
by = {k: [] for k in LIB}
for s in sorted(undef - helpers): by[home(s)].append(s)
by['sys'] += ['dyld_stub_binder', '___udivsi3', '_dlsym', '_dlopen', '_abort'] # used by clang_rt itself
for k, path in LIB.items():
    syms = sorted(set(by[k]) - helpers)
    if not syms: continue
    with open(f'{out}/stubs/{k}.tbd', 'w') as f:
        f.write('--- !tapi-tbd\ntbd-version: 4\ntargets: [ armv7-ios ]\ninstall-name: \'%s\'\nexports:\n  - targets: [ armv7-ios ]\n    symbols: [ %s ]\n...\n' % (path, ', '.join("'%s'" % s for s in syms)))
if '-v' in sys.argv:
    for k in by: print(k, by[k])
