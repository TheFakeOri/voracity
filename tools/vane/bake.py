"""Paints a model of Vane's: bake.py OUT.glb WORK [(object, size)] scale-of-detail [cpu]. Started by make.py on the .blend. Works as Aldane's does, with other stuffs:
bronze gone green where the rain ran, iron that is rust but for where it strikes, cloth stiff with mud, the red wool of a bell rope."""
import os, sys
src = open(os.path.dirname(os.path.abspath(__file__)) + '/../aldane/bake.py', encoding='utf-8').read()
STUFF = '''
    n = {'claw': 'skin'}.get(n, n); edge = None
    if n in ('bronze', 'inside', 'iron', 'brass', 'clapper'):
        bv = t.nodes.new('ShaderNodeBevel'); bv.samples = 4; bv.inputs['Radius'].default_value = .005 * U; dt = t.nodes.new('ShaderNodeVectorMath'); dt.operation = 'DOT_PRODUCT'; t.links.new(bv.outputs[0], dt.inputs[0]); t.links.new(t.nrm, dt.inputs[1]); edge = (1 - N(t, dt.outputs['Value'])).step(.004, .09)
    if n in ('cloth', 'lining', 'gown', 'linen', 'scarf', 'sally'):
        hem = attribute(t, 'hem')[0]; k = 520 / U; weave = ((t.x + t.y * .6) * k).m('SINE') * (t.z * k).m('SINE'); slub = noise(t, 1, 2, .6, stretched(t, (300 / U, 300 / U, 14 / U)))
        a, b, dark = {'cloth': ((.026, .024, .021), (.060, .054, .045), (.030, .022, .014)), 'lining': ((.060, .034, .020), (.105, .062, .036), (.020, .014, .010)), 'gown': ((.030, .027, .025), (.056, .050, .045), (.026, .019, .012)), 'linen': ((.20, .165, .115), (.34, .29, .215), (.060, .042, .026)), 'scarf': ((.085, .020, .016), (.150, .038, .028), (.028, .012, .010)), 'sally': ((.200, .024, .020), (.300, .045, .034), (.050, .020, .014))}[n]
        base = mix(t, (big * .6 + mid * .4).step(.36, .64), a, b)
        if n == 'sally': stripe = ((t.z * 15 + (mid - .5) * .25).frac() - .5).abs().step(.18, .24); base = mix(t, stripe, base.o, (.37, .32, .25)); weave = noise(t, 420, 3, .7) * 2 - 1
        base = mix(t, slub.step(.35, .75) * .35, base.o, tuple(v * .55 for v in a)); base = mix(t, weave.step(-.2, .8) * .16, base.o, tuple(v * .5 for v in a))
        fade = noise(t, 7 / U, 6, .66).step(.50, .70) * .40; base = mix(t, fade, base.o, tuple(v * 1.55 for v in b)); base = mix(t, (cav * 1.6).step(.06, .85) * .72, base.o, tuple(v * .45 for v in dark))
        run = noise(t, 1, 4, .62, stretched(t, (19, 19, 2.2))); mud = ((.62 - t.z) * 1.5 + (run - .5) * 1.1 + (mid - .5) * .5).step(.05, .75) * (.92 if n in ('cloth', 'lining', 'gown') else .6); splash = noise(t, 46, 5, .66).step(.60, .67) * (1.05 - t.z).step(.0, .8) * .7
        base = mix(t, (mud + splash).sat(), base.o, (.066, .047, .029)); base = mix(t, (hem * 1.1 + (mid - .5) * 1.1).step(.25, 1.) * .6, base.o, tuple(v * .5 for v in dark))
        rough = .90 + (mid - .5) * .12; height = weave * (1.6 if n in ('linen', 'sally') else .6) + slub * 1.8 + noise(t, 16 / U, 5, .6, dist=1.2) * 7 + mid * 1.4 + mud * mid * 4
    elif n in ('bronze', 'inside'):                                             # where the rain runs it is pale green, in the hollows nearly black, and brown metal where it rubs
        run = noise(t, 1, 5, .6, stretched(t, (26, 26, 2.4))); spots = noise(t, 62, 6, .7); cast = noise(t, 210, 4, .6)
        base = mix(t, (big * .5 + mid * .5).step(.32, .66), (.072, .046, .024), (.140, .088, .040)); green = ((run - .5) * 2.0 + (mid - .5) * 1.0 + .62 - edge * 1.5).step(.12, .78)
        skin = mix(t, (run * .5 + spots * .5).step(.38, .62), (.058, .104, .086), (.150, .225, .185)); base = mix(t, green * .92, base.o, skin.o); base = mix(t, spots.step(.60, .68) * .7, base.o, (.020, .026, .022)); base = mix(t, run.step(.60, .74) * .45, base.o, (.24, .30, .25))
        base = mix(t, (cav * 1.7).step(.10, .85) * .85, base.o, (.016, .019, .015)); base = mix(t, edge * .80, base.o, (.34, .215, .095)); crust = green * (1 - edge * .8).sat(); rough = .40 + crust * .36 + (mid - .5) * .16; metal = (1 - crust * .80).sat(); height = crust * 3.0 + spots * 2.6 + cast * 1.3
        if n == 'inside': base = mix(t, .75, base.o, (.012, .010, .008)); rough = zero + .85; metal = metal * .4
    elif n in ('iron', 'clapper'):
        pit = noise(t, 75 / U, 6, .7); flake = noise(t, 20 / U, 6, .68, dist=.6); far = attribute(t, 'hem')[0]; worn = (edge * .9 + far * .95 + (mid - .5) * .9 - flake * .25).step(.25, .95)
        base = mix(t, mid.step(.3, .7), (.030, .027, .026), (.062, .055, .050)); rust = (flake + (pit - .5) * .5).step(.44, .62); base = mix(t, rust * .88, base.o, mix(t, pit.step(.35, .65), (.085, .034, .015), (.190, .082, .034)).o)
        base = mix(t, (cav * 1.5).step(.08, .8) * .8, base.o, (.014, .010, .008)); base = mix(t, worn * .80, base.o, (.235, .222, .205)); metal = (1 - rust * .85 + worn).sat() * .95; rough = .50 + rust * .36 - worn * .13 + (pit - .5) * .14; height = rust * 2.4 + pit * 3.0 + noise(t, 9 / U, 4) * 4
    elif n == 'brass':
        tar = (cav * 1.3 + (mid - .5) * 1.5 + .25).step(.15, .8); base = mix(t, mid, (.30, .195, .070), (.44, .30, .115)); base = mix(t, tar * .80, base.o, (.060, .042, .020)); base = mix(t, noise(t, 30, 5, .7).step(.60, .70) * .5, base.o, (.070, .105, .080)); base = mix(t, edge * .5, base.o, (.62, .45, .19)); metal = 1 - tar * .4; rough = .34 + tar * .34; height = mid * 1.2 + noise(t, 120, 4) * .8
    elif n == 'leather':
        grain = cells(t, 190); crease = noise(t, 24, 6, .66, dist=1.); base = mix(t, (big * .5 + mid * .5).step(.34, .66), (.046, .026, .014), (.098, .057, .030)); base = mix(t, crease.step(.56, .68) * .55, base.o, (.150, .100, .062)); base = mix(t, (cav * 1.6).step(.06, .8) * .8, base.o, (.012, .008, .006)); mud = ((.20 - t.z) * 5 + (mid - .5) * 1.7).step(.05, .9) * .85
        base = mix(t, mud, base.o, (.072, .052, .033)); rough = .56 + mud * .34 + (mid - .5) * .2; height = grain.step(0, .09) * 1.0 + crease * 5 + mud * mid * 6
    elif n == 'rope':
        fib = noise(t, 1, 3, .6, stretched(t, (420, 420, 90))); base = mix(t, (mid * .6 + fib * .4).step(.34, .66), (.150, .105, .056), (.315, .240, .145)); base = mix(t, (cav * 1.9).step(.08, .8) * .85, base.o, (.034, .023, .013)); rough = zero + .92; height = fib * 5 + mid
    elif n in ('skin', 'face'):
        sinew = noise(t, 1, 4, .6, stretched(t, (130, 130, 26))); base = mix(t, (mid * .6 + big * .4).step(.35, .65), (.215, .165, .130), (.330, .270, .220)); base = mix(t, sinew.step(.52, .72) * .40, base.o, (.125, .078, .066)); base = mix(t, noise(t, 60, 5, .7).step(.58, .72) * .40, base.o, (.085, .055, .042)); base = mix(t, (cav * 1.5).step(.05, .75) * (.93 if n == 'face' else .80), base.o, (.030, .018, .014))
        rough = .58 + (mid - .5) * .25; height = sinew * 2.6 + noise(t, 210, 4, .6) * 1.4
    elif n == 'eye':
        far = attribute(t, 'hem')[0]; vein = noise(t, 260, 4, .6); base = mix(t, far.step(.50, 1.5), (.66, .62, .52), (.40, .27, .18)); base = mix(t, vein.step(.56, .66) * far.step(.5, 1.) * .5, base.o, (.24, .06, .040)); iris = far.step(.62, .54); base = mix(t, iris, base.o, (.33, .40, .36)); base = mix(t, far.step(.20, .15), base.o, (.004, .004, .004)); em = mix(t, far.step(1.6, .4), (0, 0, 0), (.055, .060, .052)); rough = zero + .12
'''
a = src.index("    if n in ('cloth', 'lining', 'gown'):"); b = src.index('    t.base, t.em = base, em')
whole = src[:a] + STUFF.lstrip('\n') + src[b:]
if 'cpu' in sys.argv: whole = whole.replace('ao.samples = 12', 'ao.samples = 6').replace('sc.cycles.samples = 16', 'sc.cycles.samples = 5')      # a quarter of an hour instead of an hour
exec(compile(whole, 'vane_bake', 'exec'))
