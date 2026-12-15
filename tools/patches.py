"""Hand-written replacements for single guest instructions, keyed by guest address (gen.py applies them while lifting).

Two games, each with a table of its own, picked by its main's build id (select, called by gen.py): Super Mario Galaxy
and Super Mario Galaxy 2, both v1.2.0, main at MAIN_BASE (runtime/rt.h). Addresses below are offsets into main.

Each entry: a function (gen, address) -> C statement that runs in place of that instruction. Any change here changes
GAMELIB_ID (Makefile): every player's game code is rebuilt after updating.
"""
MAIN = 0x7640000000
PATCHES = {}   # the module's being generated (select)
VARIANTS = {}


def own(gen, a):
    """The instruction's own code, as gen.py would emit it"""
    code = ' '.join(x.strip() for x in gen.render_single(gen.lift(a), a, *gen.here))
    assert code, f'{a:#x}: nothing left of the instruction'
    return code


def load(reg, was, fn):
    """`mov wN, #was` (or the movk that completes it) -> wN = fn(was): the game's constant, as runtime has it now"""
    def patch(gen, a):
        assert gen.word(a) & 31 == reg and gen.word(a) & 0x7F800000 in (0x52800000, 0x72800000), f'{a:#x}: not a load of w{reg}'
        assert f'{was >> 16:#x}' in gen.lift(a).code or f'{was:#x}' in gen.lift(a).code, f'{a:#x}: not {was:#x}: {gen.lift(a).code}'
        return f'{{ extern uint32_t {fn}(uint32_t); c->x[{reg}] = {fn}({was:#x}u); }}'
    return patch


def layout_adjust(reg, was, this):
    """load, told which LayoutManager it's for (its register)"""
    def patch(gen, a):
        load(reg, was, 'x')(gen, a)  # (its checks)
        return f'{{ extern uint32_t rt_layout_adjust_of(uint32_t, uint64_t); c->x[{reg}] = rt_layout_adjust_of({was:#x}u, c->x[{this}]); }}'
    return patch


def before(fn, arg):
    """Calls the runtime's fn(arg), then the instruction"""
    return lambda gen, a: f'{{ extern void {fn}(uint32_t); {fn}({arg}); }} ' + own(gen, a)


def own_float0(fn):
    """s0 = fn(s0), then the instruction"""
    return lambda gen, a: f'{{ extern uint32_t {fn}(uint32_t); c->v[0] = {fn}((uint32_t)c->v[0]); }} ' + own(gen, a)


# ---- The picture's shape (runtime/hle/picture.c). Galaxy lays itself out for two: 4:3, 608 units wide, and 16:9, 832
# (812 in the second game), always 456 high; its camera's aspect is 16 / 9, or that width over that height. Any other
# window is a third: the same functions, with the window's width.
PICTURE = {
    'smg1': {
        0xe720c: own_float0('rt_fovy'),                           # CameraContext::setFovy
        0x1d9ec: load(19, 0x340, 'rt_screen_width'),              # MR::getScreenWidth
        0x92dcc: load(8, 0x3fe38e39, 'rt_screen_aspect'),         # CameraContext::getAspect
        0xe73bc: load(8, 0x3fe38e39, 'rt_screen_aspect'),         # ... inlined: CameraContext::updateProjectionMtx
        0xa25c4: load(8, 0x44500000, 'rt_screen_width_f'),        # screen position -> frame buffer position
        0x12d39c: load(8, 0x44500000, 'rt_screen_width_f'),       # frame buffer position -> screen position
        # the 2D's layouts are placed on a 4:3 screen stretched to the picture's; their pieces are squeezed back to
        # their own shape by 3 / 4 for 16:9 (nw4r's "location adjust"), the ones that should fill it not
        0x1d468: layout_adjust(20, 0x3f400000, 19),               # LayoutManager::calcAnim
        0x279c60: load(8, 0x3f400000, 'rt_layout_adjust'),        # MR::copyLayoutDrawInfoWithAspect
        0x2f98e4: load(9, 0x3f3b13b1, 'rt_layout_adjust'),        # (608 / 832)
        0x2f99a4: load(9, 0x3f3b13b1, 'rt_layout_adjust'),
        **{a: load(r, 0x3f800000, 'rt_layout_adjust_y') for a, r in ((0x1d470, 8), (0x279c50, 10), (0x2f98dc, 8), (0x2f999c, 8))},
        0x13dd0c: load(8, 0x3faa9fbe, 'rt_screen_aspect'),        # (1.333, the same the other way round)
        # Mario's shadow (CollisionShadow::drawAndCaptureTex): his silhouette goes into a texture through a circle drawn
        # in 2D, its place and size made for the 832 units. In a wider window it missed most of him
        0x9fae0: before('rt_screen_own_width', 1),
        0x9fbe8: before('rt_screen_own_width', 0),
    },
    'smg2': {
        0x2fff2c: own_float0('rt_fovy'),                          # CameraContext::setFovy
        0x2d8968: own_float0('rt_fovy_own'),                      # one kept while the camera zooms, to be set again
        0xe2be4: load(9, 0x32c, 'rt_screen_width'),
        0x2ffeb8: load(8, 0x3fe3ee09, 'rt_screen_aspect'),
        0xe2c60: load(8, 0x444b0000, 'rt_screen_width_f'),
        0xe2cbc: load(8, 0x444b0000, 'rt_screen_width_f'),
        0x99f78: load(8, 0x3f408312, 'rt_layout_squeeze'),
        # (608 / 812)
        0x2553f0: layout_adjust(9, 0x3f3faf4a, 19),               # LayoutManager::calcAnim
        **{a: load(9, 0x3f3faf4a, 'rt_layout_adjust') for a in (0x261fec, 0x2620ac)},
        **{a: load(8, 0x3f800000, 'rt_layout_adjust_y') for a in (0x2553e8, 0x261fe4, 0x2620a4)},
        **{a: load(r, 0x3f3faf4a, 'rt_layout_squeeze') for a, r in ((0x298318, 25), (0x29858c, 8), (0x29861c, 8), (0x2986a8, 8))},
        0x2554bc: load(26, 0x3faaf287, 'rt_screen_aspect'),       # (812 / 608)
        0x25cfec: load(8, 0x3faa9fbe, 'rt_screen_aspect'),        # (1.333)
        # the storybook levels' page (StoryBook): a model held before the camera, its edge the picture's frame
        0x194de8: lambda gen, a: '{ extern void rt_widen_matrix(uint64_t); rt_widen_matrix(c->sp + 0x30); } ' + own(gen, a),
        0x224f38: before('rt_screen_own_width', 1),               # Mario's shadow
        0x225040: before('rt_screen_own_width', 0),
    },
}

def full_resolution(gen, a):
    """`fcsel s0, s1, s0, gt`: the next frame's resolution -> 1"""
    assert gen.word(a) == 0x1E20CC20, f'{a:#x}: {gen.word(a):#x}'
    return '{ c->v[0] = 0x3F800000u; }'


# ---- Full resolution always. The Switch's picture shrinks as its GPU gets busy: 1 down to 0.3 of its pixels or so, chosen
# each frame by how long the GPU took, and at most what ScreenResolutionInfo.txt or a cutscene says
RESOLUTION = {'smg1': {0x4a8e0: full_resolution}, 'smg2': {0x98e10: full_resolution}}

def unless(fn):
    """The instruction (a call), unless the runtime's fn() says not to"""
    return lambda gen, a: f'{{ extern uint32_t {fn}(void); if (!{fn}()) {{ {own(gen, a)} }} }}'


# ---- (test) LARECOMP_WARP (runtime/hle/game.c): another galaxy than the one a new file starts in
WARP = {'smg1': {0x25fb38: unless('rt_no_prologue')}}

def after(fn, *regs):
    """The instruction, then the runtime's fn(registers)"""
    args = ', '.join(f'c->x[{r}]' if r != 'sp' else 'c->sp' for r in regs)
    return lambda gen, a: own(gen, a) + f' {{ extern void {fn}({", ".join(["uint64_t"] * len(regs))}); {fn}({args}); }}'


# ---- Steering by tilting the controller, with the left stick (runtime/hle/motion.c)
TILT = {
    'smg1': {
        0x48bc10: after('rt_ball_tilt', 20, 19),    # SphereAccelSensorController::clacXY: both results stored
        0x491698: after('rt_ray_tilt', 'sp'),       # SurfRay::updateRotate: the controller's acceleration just read
        0x485c40: after('rt_ray_tutorial', 19),     # SurfRayTutorial::update
        0x48c368: after('rt_ball_tutorial', 19),    # TamakoroTutorial::control
    },
    'smg2': {
        0x315e48: after('rt_ball_tilt', 20, 19),    # SphereAccelSensorController::clacXY
        0x3166f0: after('rt_ball_tutorial', 19),    # TamakoroTutorial::control
    },
}

# ---- The texts, as they're loaded: "tilt" and "aim" get signs of their own (runtime/hle/messages.c)
MESSAGES = {
    'smg1': {0x2773e4: after('rt_messages_bmg', 20, 0)},  # MessageData's constructor, with both its files
    'smg2': {0xa01ec: after('rt_messages_msbt', 0)},      # LMS_InitMessage
}

def skip_movie(gen, a):
    """After MR::isActiveMoviePlayer(): on to the part that ends the movie, when asked to"""
    to = a - 0x3114c0 + 0x311564
    return f'{{ extern uint32_t rt_skip_movie(void); if ((c->x[0] & 1) && rt_skip_movie()) goto L_{to:x}; }} ' + own(gen, a)


# ---- Skipping cutscenes (runtime/hle/skip.c)
SKIP = {
    'smg1': {
        0xfcdc8: after('rt_demo_director', 19),     # DemoDirector's constructor, at its end
        0x1e2f4: unless('rt_no_3d'),                # GameScene::draw: draw3D
        0x3114c0: skip_movie,                       # MoviePlayingSequence::trySkip
    },
    'smg2': {0x1959e0: after('rt_demo_director', 19), 0x184458: unless('rt_no_3d')},
}

def no_loss(cheat):
    """`sub w8, w8, #1`: not while the cheat is on"""
    def patch(gen, a):
        assert gen.word(a) == 0x51000508, f'{a:#x}: {gen.word(a):#x}'
        return own(gen, a) + f' {{ extern uint32_t rt_cheat(uint32_t); if (rt_cheat({cheat})) c->x[8] = (uint32_t)(c->x[8] + 1); }}'
    return patch


def no_less(cheat):
    """`add w8, w8, w1`, a count's change: nothing is taken from it while the cheat is on"""
    def patch(gen, a):
        assert gen.word(a) & 0xFFFFFFE0 == 0x0B010100, f'{a:#x}: {gen.word(a):#x}'
        return f'{{ extern uint32_t rt_cheat(uint32_t); if ((int32_t)c->x[1] < 0 && rt_cheat({cheat})) c->x[1] = 0; }} ' + own(gen, a)
    return patch


# ---- Cheats (runtime/hle/cheats.c): MarioActor's health wherever it loses one, the lives, the Star Bits
HEALTH, LIVES, STAR_BITS = 0, 1, 2
CHEATS = {
    'smg1': {
        **{a: no_loss(HEALTH) for a in (0x6b120, 0x25cfd0, 0x337634, 0x337694, 0x3376e4, 0x337734, 0x337784, 0x3377d4, 0x3378a8)},
        0x2356ac: no_less(LIVES),        # GameDataPlayerStatus::addPlayerLeft
        0x178824: no_less(STAR_BITS),    # the count of the stage
        0x1ecd64: no_less(STAR_BITS),    # GameDataPlayerStatus::addStockedStarPiece: the Observatory's
    },
    'smg2': {
        0x1ee07c: no_loss(HEALTH), 0x1fb520: no_loss(HEALTH),
        0xac864: no_less(LIVES),
        0xa49dc: no_less(STAR_BITS), 0xac898: no_less(STAR_BITS),  # the stage's, the Starship's and the maps'
    },
}

def bl_to(gen, a):
    """Where the `bl` at a goes (None: not a bl)"""
    w = gen.word(a)
    if w >> 26 != 0x25: return None
    imm = w & 0x3FFFFFF
    return a + ((imm - (1 << 26) if imm & 1 << 25 else imm) << 2)


def yoshi_asks(gen, a):
    """`bl` MR::isStarPointerPointing1P in a YoshiFunction::tryYoshi*: its YoshiLockOnTarget (x19) is asking. Automatic: the
    runtime answers (the pointer is hidden then, and the game's own check would stop at that)"""
    assert bl_to(gen, a) == MAIN + 0xfd360, f'{a:#x}: not a call to MR::isStarPointerPointing1P'
    return (f'{{ extern uint32_t rt_yoshi_aim_ask(Cpu *, uint64_t); extern void rt_yoshi_aim_in(uint64_t); c->x[30] = {a + 4:#x}ull; '
            f'if (!rt_yoshi_aim_ask(c, c->x[19])) {{ rt_yoshi_aim_in(c->x[19]); {own(gen, a)} rt_yoshi_aim_in(0); }} }}')


def yoshi_point(gen, a):
    """`bl` StarPointerTarget::isPointing: answered by the runtime while a tryYoshi* asks"""
    assert bl_to(gen, a) == MAIN + 0x25b684, f'{a:#x}: not a call to StarPointerTarget::isPointing'
    return (f'{{ extern uint32_t rt_yoshi_aim_point(Cpu *); c->x[30] = {a + 4:#x}ull; '
            f'if (!rt_yoshi_aim_point(c)) {{ {own(gen, a)} }} }}')


# ---- Yoshi's aim (runtime/hle/yoshi_aim.c): what his tongue can grab counts as pointed at near the pointer, or the nearest
YOSHI_AIM = {
    'smg2': {
        **{a: yoshi_asks for a in (0x20b514, 0x20b594, 0x20b618, 0x20b694, 0x20b714)},  # tryYoshiEat, Lick, Capture, Pull, Projectile
        0xfd470: yoshi_point,  # MR::isStarPointerPointing1P: the pointer on the thing?
    },
}

GAMES = {  # main's build id (its first digits) -> its tables
    '0b4724e22d51a00b': [PICTURE['smg1'], RESOLUTION['smg1'], WARP['smg1'], TILT['smg1'], SKIP['smg1'], CHEATS['smg1'], MESSAGES['smg1']],
    'c3225b609ad4f3ba': [PICTURE['smg2'], RESOLUTION['smg2'], TILT['smg2'], SKIP['smg2'], CHEATS['smg2'], MESSAGES['smg2'], YOSHI_AIM['smg2']],
}


def select(build_id, base):
    """The patches of the module with this build id, loaded at base (none for another version, or the SDK)"""
    PATCHES.clear()
    VARIANTS.clear()
    for tables in (t for b, t in GAMES.items() if build_id.startswith(b)):
        for t in tables:
            for off, f in t.items():
                assert base + off not in PATCHES, hex(off)
                PATCHES[base + off] = f
    return len(PATCHES)
