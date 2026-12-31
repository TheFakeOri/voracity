"""Paints a model with Cycles and writes the .glb: bake.py OUT.glb WORK [(object, size)] scale-of-detail. Started by make.py on the .blend.
Sallow cloth that has drawn up something black from the ground, bone, skin dried onto it, dark iron. Only the pale suns and the eyes behind the mask shine, and those hardly."""
import bpy, math, os, sys
import numpy as np
A = sys.argv[sys.argv.index('--') + 1:]; OUT, WORK, jobs, U = A[0], A[1], eval(A[2]), float(A[3]); sc = bpy.context.scene; name0 = os.path.basename(OUT)[:-4]
arm = next(o for o in sc.objects if o.type == 'ARMATURE'); arm.data.pose_position = 'REST'
sc.render.engine = 'CYCLES'; pr = bpy.context.preferences.addons['cycles'].preferences
for t in ('OPTIX', 'CUDA'):
    try: pr.compute_device_type = t; pr.get_devices(); break
    except Exception as e: print(e)
for d in pr.devices: d.use = d.type != 'CPU'
sc.cycles.device = 'CPU' if 'cpu' in A[4:] else 'GPU'; sc.cycles.use_denoising = False
phase = open(os.path.dirname(os.path.abspath(__file__)) + '/../phase/bake.py', encoding='utf-8').read(); exec(phase[phase.index('class N:'):phase.index('U=float(')])      # its little language for shader nodes
def attribute(t, n):
    a = t.nodes.new('ShaderNodeAttribute'); a.attribute_name = n; s = t.nodes.new('ShaderNodeSeparateXYZ'); t.links.new(a.outputs['Vector'], s.inputs[0]); return N(t, a.outputs['Fac']), N(t, s.outputs[0]), N(t, s.outputs[1]), N(t, s.outputs[2])
def cells(t, scale, vec=None):
    v = t.nodes.new('ShaderNodeTexVoronoi'); v.feature = 'DISTANCE_TO_EDGE'; v.inputs['Scale'].default_value = scale; t.links.new(vec or t.pos, v.inputs['Vector']); return N(t, v.outputs[0])
def build(mat):
    mat.use_nodes = True; t = T(mat.node_tree); n = mat.name.split('.')[0]
    ao = t.nodes.new('ShaderNodeAmbientOcclusion'); ao.samples = 12; ao.inputs['Distance'].default_value = .12 * U; AO = N(t, ao.outputs['AO']); cav = 1 - AO
    big, mid, fine = noise(t, 5 / U, 5), noise(t, 26 / U, 6, .62), noise(t, 170 / U, 3); zero = AO * 0; em = mix(t, 0., (0, 0, 0), (0, 0, 0)); metal = zero; height = fine * .1
    if n in ('cloth', 'lining', 'gown'):
        hem = attribute(t, 'hem')[0]; k = 520 / U; weave = ((t.x + t.y * .6) * k).m('SINE') * (t.z * k).m('SINE'); slub = noise(t, 1, 2, .6, stretched(t, (300 / U, 300 / U, 14 / U)))
        a, b, dark = {'cloth': ((.140, .086, .018), (.270, .180, .044), (.020, .014, .008)), 'lining': ((.085, .048, .014), (.14, .085, .028), (.018, .012, .006)), 'gown': ((.012, .012, .015), (.030, .029, .034), (.045, .036, .022))}[n]
        base = mix(t, (big * .6 + mid * .4).step(.36, .64), a, b); base = mix(t, slub.step(.35, .75) * .35, base.o, tuple(v * .55 for v in a)); base = mix(t, weave.step(-.2, .8) * .16, base.o, tuple(v * .5 for v in a))
        spots = noise(t, 9 / U, 7, .7).step(.57, .72) * .5; grime = (hem * .95 + (mid - .5) * 1.3).step(.12, 1.05) * .88; base = mix(t, spots, base.o, tuple(v * 1.6 for v in dark)); base = mix(t, (cav * 1.6).step(.06, .85) * .80, base.o, dark); base = mix(t, grime, base.o, dark)
        rough = .88 + (mid - .5) * .12; height = weave * .5 + slub * 1.6 + noise(t, 16 / U, 5, .6, dist=1.2) * 7 + mid * 1.4
        if n != 'gown' and name0 in ('aldane', 'curtain'):                  # drawn up from the ground, further in some threads than in others, and run down from the shoulders
            run = noise(t, 1, 4, .62, stretched(t, (17 / U, 17 / U, 1.5 / U))); wet = ((1.02 * U ** .5 - t.z + (run - .5) * 2.1 + (big - .5) * .5) * (1 / U ** .5)).step(.02, .62); drip = run.step(.56, .68) * noise(t, 2.2 / U, 3).step(.44, .56) * .88
            if name0 == 'aldane':                                                # and out from under the hood, around the mouth
                near = t.nodes.new('ShaderNodeVectorMath'); near.operation = 'DISTANCE'; t.links.new(t.pos, near.inputs[0]); near.inputs[1].default_value = (0, -.235, 1.845); drip = drip + (N(t, near.outputs['Value']) + (run - .5) * .34 + (mid - .5) * .10).step(.27, .15)
            soak = (wet * .94 + drip).sat(); base = mix(t, soak, base.o, (.0085, .0075, .0080)); rough = rough - soak * .30; height = height + soak * 1.2
    elif n == 'mask':
        _, x, y, back = attribute(t, 'face'); q = 5; vec = t.nodes.new('ShaderNodeCombineXYZ'); t.links.new(x.o, vec.inputs[0]); t.links.new(y.o, vec.inputs[1]); warp = noise(t, 3, 4, .6, vec.outputs[0]); w2 = noise(t, 7, 4, .6, vec.outputs[0]); ax = x.abs()
        base = mix(t, (warp * .7 + w2 * .3).step(.35, .65), (.50, .455, .36), (.68, .64, .54)); base = mix(t, (cav * 1.4).step(.05, .8) * .7, base.o, (.13, .09, .045)); base = mix(t, (x * x + y * y).step(.62, 1.0) * .55, base.o, (.24, .17, .085)); 
        e = None
        for sd, ex, ey, ew, eh in ((1, .385, .08, .245, .185), (-1, .365, .10, .215, .155)):      # as EYES in body.py
            u, v = x * sd - ex, y - ey; q = ((u * (1 / ew)) * (u * (1 / ew)) + ((v + u * .16) * (1 / eh)) * ((v + u * .16) * (1 / eh))).m('SQRT'); e = q if e is None else e.m('MINIMUM', q)
        soot = (e + (warp - .5) * .9).step(1.75, .95); run = ((ax - .37 - (w2 - .5) * .10).abs() + (y * -1).step(-.1, 1.0) * .05).step(.115, .055) * y.step(.12, .02) * noise(t, 1, 3, .6, squeezed(t, vec.outputs[0], (13, 1.6, 1))).step(.42, .54)
        crack = cells(t, 2.1, warped(t, vec.outputs[0], warp)).step(.020, .005) * (noise(t, 1.7, 2, .5, vec.outputs[0]) + y.step(.35, -.35) * .14).step(.47, .53)
        base = mix(t, (soot * .93 + run * .95).sat(), base.o, (.0065, .0055, .0055)); base = mix(t, crack, base.o, (.020, .014, .010)); base = mix(t, y.step(-.18, -.42) * w2.step(.35, .62) * .75, base.o, (.085, .042, .024)); base = mix(t, back, base.o, (.05, .036, .020))
        rough = .50 + (w2 - .5) * .3 - (soot + run).sat() * .22 + back * .3; height = crack * -5 + w2 * .8 + fine * .1 + run * .8
    elif n == 'gold':
        bv = t.nodes.new('ShaderNodeBevel'); bv.samples = 8; bv.inputs['Radius'].default_value = .004 * U; dt = t.nodes.new('ShaderNodeVectorMath'); dt.operation = 'DOT_PRODUCT'; t.links.new(bv.outputs[0], dt.inputs[0]); t.links.new(t.nrm, dt.inputs[1]); edge = (1 - N(t, dt.outputs['Value'])).step(.004, .09)
        tar = (cav * 1.3 + (mid - .5) * 1.5 + .22).step(.15, .8); base = mix(t, mid, (.030, .025, .021), (.075, .058, .040)); base = mix(t, noise(t, 14 / U, 6, .7).step(.52, .68) * .8, base.o, (.150, .094, .034)); base = mix(t, tar * .82, base.o, (.012, .010, .009)); base = mix(t, edge * .55, base.o, (.34, .235, .095)); rough = .46 + tar * .32 - edge * .1; metal = 1 - tar * .45; height = mid * 1.1 + noise(t, 60 / U, 4) * .6
    elif n in ('claw', 'bone'):                                             # hem: how far the black has crept, from the tips
        far = attribute(t, 'hem')[0]; k = 1.35 if n == 'bone' else 1.; sinew = noise(t, 1, 4, .6, stretched(t, (150, 150, 26)))
        base = mix(t, (mid * .6 + big * .4).step(.35, .65), (.235 * k, .196 * k, .150 * k), (.400 * k, .355 * k, .285 * k)); base = mix(t, sinew.step(.50, .72) * .50, base.o, (.115, .078, .060)); base = mix(t, noise(t, 60, 5, .7).step(.58, .72) * .45, base.o, (.070, .050, .038)); base = mix(t, (cav * 1.5).step(.08, .8) * .85, base.o, (.030, .020, .016))
        base = mix(t, (far * 1.25 + (mid - .5) * .9).step(.10, .80), base.o, (.0095, .0080, .0085)); rough = .56 - far * .22 + (mid - .5) * .3; height = sinew * 3.2 + noise(t, 210, 4, .6) * 1.2
    elif n == 'eye':                                                        # hem: the angle from where it looks
        far = attribute(t, 'hem')[0]; vein = noise(t, 260, 4, .6); base = mix(t, far.step(.50, 1.5), (.62, .56, .40), (.40, .24, .13)); base = mix(t, vein.step(.56, .66) * far.step(.5, 1.) * .5, base.o, (.20, .050, .030)); iris = far.step(.66, .58); base = mix(t, iris, base.o, (.33, .235, .060)); base = mix(t, far.step(.30, .25), base.o, (.001, .001, .001))
        em = mix(t, far.step(.24, .30) * far.step(1.7, .6), (0, 0, 0), (.30, .235, .115)); rough = zero + .12
    elif n == 'skin': base = mix(t, mid, (.012, .011, .013), (.034, .031, .034)); base = mix(t, noise(t, 40, 5, .7).step(.55, .7) * .5, base.o, (.075, .066, .060)); rough = .58 + (mid - .5) * .3; height = noise(t, 90, 5, .6) * 2.5
    elif n == 'void': base = mix(t, 0., (.0015, .0015, .002), (0, 0, 0)); rough = zero + .97; height = zero
    elif n in ('stone', 'star'):
        c = .5 if n == 'star' else 1.; base = mix(t, mid, (.004, .004, .006), (.013, .012, .016)); rough = .16 + mid * .22; height = mid * .6
        if n == 'star': f = t.nodes.new('ShaderNodeVectorMath'); base = mix(t, fine.step(.68, .74) * .6, base.o, (.16, .14, .10)); rough = .62 + mid * .2
    elif n == 'sun': lim = noise(t, 9, 5, .6); base = mix(t, lim.step(.35, .65), (.36, .27, .115), (.52, .42, .22)); em = mix(t, lim.step(.3, .7), (.16, .115, .045), (.30, .23, .11)); rough = zero + .9
    elif n == 'tower': base = mix(t, mid.step(.3, .7), (.050, .043, .030), (.105, .088, .058)); base = mix(t, (cav * 1.5).step(.1, .9) * .8, base.o, (.010, .009, .008)); base = mix(t, ((t.z * 9).frac().step(.88, .96)) * .6, base.o, (.016, .014, .012)); rough = zero + .9; height = mid * 5
    t.base, t.em = base, em; t.rough = rough if isinstance(rough, N) else zero + rough
    cb = t.nodes.new('ShaderNodeCombineColor'); t.links.new(AO.o, cb.inputs[0]); t.links.new(t.rough.sat().o, cb.inputs[1]); t.links.new(metal.sat().o, cb.inputs[2]); t.orm = cb.outputs[0]
    bp = t.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value = .6; bp.inputs['Distance'].default_value = .0009 * U; t.links.new(height.o, bp.inputs['Height'])
    t.e = t.nodes.new('ShaderNodeEmission'); t.d = t.nodes.new('ShaderNodeBsdfDiffuse'); t.links.new(bp.outputs[0], t.d.inputs['Normal']); t.out = t.nodes.new('ShaderNodeOutputMaterial'); t.img = t.nodes.new('ShaderNodeTexImage'); mat.node_tree.nodes.active = t.img; return t
def stretched(t, s): m = t.nodes.new('ShaderNodeMapping'); m.inputs['Scale'].default_value = s; t.links.new(t.pos, m.inputs[0]); return m.outputs[0]
def squeezed(t, v, s): m = t.nodes.new('ShaderNodeMapping'); m.inputs['Scale'].default_value = s; t.links.new(v, m.inputs[0]); return m.outputs[0]
def warped(t, v, by): m = t.nodes.new('ShaderNodeVectorMath'); m.operation = 'ADD'; c = t.nodes.new('ShaderNodeCombineXYZ'); t.links.new((by * .8).o, c.inputs[0]); t.links.new((by * -.6).o, c.inputs[1]); t.links.new(v, m.inputs[0]); t.links.new(c.outputs[0], m.inputs[1]); return m.outputs[0]
trees = {}
for oname, size in jobs:
    o = bpy.data.objects[oname]; bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    if not o.data.uv_layers: o.data.uv_layers.new(name='UVMap')
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=.001, area_weight=.4, correct_aspect=False, scale_to_bounds=False)
    bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.average_islands_scale(); bpy.ops.uv.pack_islands(margin=.0014, rotate=True, scale=True); bpy.ops.object.mode_set(mode='OBJECT')
    mats = [m for m in o.data.materials]; glows = any(m.name in ('sun', 'eye') for m in mats); pics = {}
    for m in mats:
        if m.name not in trees: trees[m.name] = build(m)
    for kind in ('basecolor', 'orm', 'normal') + (('emissive',) if glows else ()):
        im = bpy.data.images.new(f'{oname}_{kind}', size, size, alpha=False); im.colorspace_settings.name = 'Non-Color' if kind in ('orm', 'normal') else 'sRGB'; pics[kind] = im
        for m in mats:
            t = trees[m.name]; t.img.image = im; m.node_tree.nodes.active = t.img
            for l in list(t.out.inputs[0].links): t.links.remove(l)
            if kind == 'normal': t.links.new(t.d.outputs[0], t.out.inputs[0])
            else: t.links.new({'basecolor': t.base.o, 'orm': t.orm, 'emissive': t.em.o}[kind], t.e.inputs[0]); t.links.new(t.e.outputs[0], t.out.inputs[0])
        sc.cycles.samples = 16; sc.render.bake.margin = 5; bpy.ops.object.bake(type='NORMAL' if kind == 'normal' else 'EMIT', margin=5); im.filepath_raw = f'{WORK}/{name0}_{oname}_{kind}.png'; im.file_format = 'PNG'; im.save(); print('BAKED', oname, kind)
    m = bpy.data.materials.new(name0 + '_' + oname.lower()); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); L = nt.links.new; out = nt.nodes.new('ShaderNodeOutputMaterial'); b = nt.nodes.new('ShaderNodeBsdfPrincipled'); L(b.outputs[0], out.inputs[0])
    def pic(k): i = nt.nodes.new('ShaderNodeTexImage'); i.image = pics[k]; return i.outputs[0]
    L(pic('basecolor'), b.inputs['Base Color']); s = nt.nodes.new('ShaderNodeSeparateColor'); L(pic('orm'), s.inputs[0]); L(s.outputs[1], b.inputs['Roughness']); L(s.outputs[2], b.inputs['Metallic']); q = nt.nodes.new('ShaderNodeNormalMap'); L(pic('normal'), q.inputs['Color']); L(q.outputs[0], b.inputs['Normal'])
    if glows: L(pic('emissive'), b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value = 1.0
    o.data.materials.clear(); o.data.materials.append(m)
    for p in o.data.polygons: p.material_index = 0
    for a in [a.name for a in o.data.attributes if a.name in ('hem', 'face')]: o.data.attributes.remove(o.data.attributes[a])
arm.data.pose_position = 'POSE'; bpy.ops.object.select_all(action='DESELECT'); arm.select_set(True); [bpy.data.objects[o].select_set(True) for o, _ in jobs]; bpy.context.view_layer.objects.active = arm; acts = len(bpy.data.actions)
bpy.ops.export_scene.gltf(filepath=OUT, export_format='GLB', use_selection=True, export_image_format='JPEG', export_image_quality=90, export_yup=True, export_animations=acts > 0, export_animation_mode='ACTIONS', export_force_sampling=True, export_frame_step=1, export_optimize_animation_size=True, export_def_bones=False, export_all_influences=False, export_attributes=False, export_vertex_color='NONE')
bpy.ops.wm.save_as_mainfile(filepath=f'{WORK}/{name0}_painted.blend'); print('WROTE', OUT, round(os.path.getsize(OUT) / 1e6, 1), 'MB')
