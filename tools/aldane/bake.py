"""Paints a model with Cycles and writes the .glb: bake.py OUT.glb WORK [(object, size)] scale-of-detail. Started by make.py on the .blend.
Worn ochre cloth with a dirty, frayed hem, bone, tarnished gold; nothing shines except the two pale suns."""
import bpy, math, os, sys
import numpy as np
A = sys.argv[sys.argv.index('--') + 1:]; OUT, WORK, jobs, U = A[0], A[1], eval(A[2]), float(A[3]); sc = bpy.context.scene; name0 = os.path.basename(OUT)[:-4]
arm = next(o for o in sc.objects if o.type == 'ARMATURE'); arm.data.pose_position = 'REST'
sc.render.engine = 'CYCLES'; pr = bpy.context.preferences.addons['cycles'].preferences
for t in ('OPTIX', 'CUDA'):
    try: pr.compute_device_type = t; pr.get_devices(); break
    except Exception as e: print(e)
for d in pr.devices: d.use = d.type != 'CPU'
sc.cycles.device = 'GPU'; sc.cycles.use_denoising = False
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
        a, b, dark = {'cloth': ((.31, .185, .036), (.47, .305, .078), (.050, .030, .012)), 'lining': ((.085, .048, .014), (.14, .085, .028), (.018, .012, .006)), 'gown': ((.012, .012, .015), (.030, .029, .034), (.045, .036, .022))}[n]
        base = mix(t, (big * .6 + mid * .4).step(.36, .64), a, b); base = mix(t, slub.step(.35, .75) * .35, base.o, tuple(v * .55 for v in a)); base = mix(t, weave.step(-.2, .8) * .16, base.o, tuple(v * .5 for v in a))
        spots = noise(t, 9 / U, 7, .7).step(.57, .72) * .5; grime = (hem * .95 + (mid - .5) * 1.3).step(.12, 1.05) * .88; base = mix(t, spots, base.o, tuple(v * 1.6 for v in dark)); base = mix(t, (cav * 1.35).step(.10, .95) * .62, base.o, dark); base = mix(t, grime, base.o, dark)
        rough = .88 + (mid - .5) * .12; height = weave * .5 + slub * 1.6 + noise(t, 16 / U, 5, .6, dist=1.2) * 7 + mid * 1.4
        if n == 'gown': base = mix(t, zero + .0, base.o, (0, 0, 0))
    elif n == 'mask':
        _, x, y, back = attribute(t, 'face'); q = 5; vec = t.nodes.new('ShaderNodeCombineXYZ'); t.links.new(x.o, vec.inputs[0]); t.links.new(y.o, vec.inputs[1]); warp = noise(t, 3, 4, .6, vec.outputs[0]); w2 = noise(t, 7, 4, .6, vec.outputs[0]); ax = x.abs()
        base = mix(t, (warp * .7 + w2 * .3).step(.35, .65), (.50, .455, .36), (.68, .64, .54)); base = mix(t, (cav * 1.4).step(.05, .8) * .7, base.o, (.13, .09, .045)); base = mix(t, (x * x + y * y).step(.62, 1.0) * .55, base.o, (.24, .17, .085)); 
        u = (ax - .37) * (1 / .185); lid = y - .150 - u * -.035 - (1 - u * u) * .030; low = y - .150 - u * -.035 + (1 - u * u) * .030; slit = lid.step(.006, -.006) * low.step(-.006, .006) * u.abs().step(1.0, .94)      # sad narrow eyes
        run = (ax - .36 - (w2 - .5) * .05).abs().step(.030, .008) * y.step(-.62, .10) * y.step(.155, .13) * w2.step(.35, .55); lips = (y + .545 + x * x * .35).abs().step(.013, .005) * ax.step(.25, .20)
        crack = cells(t, 1.5, warped(t, vec.outputs[0], warp)).step(.016, .004) * noise(t, 1.7, 2, .5, vec.outputs[0]).step(.50, .56)
        base = mix(t, run * .75, base.o, (.030, .022, .014)); base = mix(t, (crack + lips * .8).sat(), base.o, (.055, .040, .024)); base = mix(t, slit, base.o, (.002, .002, .003)); base = mix(t, back, base.o, (.05, .036, .020))
        rough = .52 + (w2 - .5) * .3 + slit * .3 + back * .3; height = (crack + lips * .5) * -5 + slit * -6 + w2 * .8 + fine * .1
    elif n == 'gold':
        bv = t.nodes.new('ShaderNodeBevel'); bv.samples = 8; bv.inputs['Radius'].default_value = .004 * U; dt = t.nodes.new('ShaderNodeVectorMath'); dt.operation = 'DOT_PRODUCT'; t.links.new(bv.outputs[0], dt.inputs[0]); t.links.new(t.nrm, dt.inputs[1]); edge = (1 - N(t, dt.outputs['Value'])).step(.004, .09)
        tar = (cav * 1.3 + (mid - .5) * 1.5 + .22).step(.15, .8); base = mix(t, mid, (.46, .285, .085), (.60, .40, .14)); base = mix(t, tar * .82, base.o, (.060, .042, .022)); base = mix(t, edge * .8, base.o, (.70, .50, .21)); rough = .40 + tar * .38 - edge * .1; metal = 1 - tar * .55; height = mid * 1.1 + noise(t, 60 / U, 4) * .6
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
def warped(t, v, by): m = t.nodes.new('ShaderNodeVectorMath'); m.operation = 'ADD'; c = t.nodes.new('ShaderNodeCombineXYZ'); t.links.new((by * .8).o, c.inputs[0]); t.links.new((by * -.6).o, c.inputs[1]); t.links.new(v, m.inputs[0]); t.links.new(c.outputs[0], m.inputs[1]); return m.outputs[0]
trees = {}
for oname, size in jobs:
    o = bpy.data.objects[oname]; bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    if not o.data.uv_layers: o.data.uv_layers.new(name='UVMap')
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=.001, area_weight=.4, correct_aspect=False, scale_to_bounds=False)
    bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.average_islands_scale(); bpy.ops.uv.pack_islands(margin=.0014, rotate=True, scale=True); bpy.ops.object.mode_set(mode='OBJECT')
    mats = [m for m in o.data.materials]; glows = any(m.name == 'sun' for m in mats); pics = {}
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
