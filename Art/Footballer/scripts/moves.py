# The clips themselves. Contact in every strike comes about 0.06s in, because the game starts the clip as the ball leaves.
CLIPS = {}
CLIPS['Idle'] = np.repeat(straight('MM_Idle')[:227], 2, axis=0)[:-1]
CLIPS['Idle'][1:-1:2] = CLIPS['Idle'][1:-1:2]
for d, c, n in (('Fwd', 2, 45), ('Bwd', 3, 64), ('Left', 2, 46), ('Right', 2, 46)): CLIPS['Walk_' + d] = loop('MF_Unarmed_Walk_' + d, c, n, legs=1.1, arms=1.1)
for d, c, n in (('Fwd', 3, 53), ('Bwd', 3, 45), ('Left', 3, 46), ('Right', 3, 52)): CLIPS['Jog_' + d] = loop('MF_Unarmed_Jog_' + d, c, n, legs=1.18 if d in ('Fwd', 'Bwd') else 1.08, arms=1.2, lean=5 if d == 'Fwd' else 0, bob=1.1)
CLIPS['Sprint'] = loop('MF_Unarmed_Jog_Fwd', 3, 53, legs=1.42, arms=1.55, lean=15, bob=1.5)

WIND = dict(pel=(4, 2, -5), hip=(10, -28, 6), spine=(6, 34, -4), head=(-6, -6, 0), Lf=(10, -7, 8.2), Lr=(0, 12, 0), Rf=(-14, 31, 30), Rr=(62, -18, 0), Rk=(-.35, -1, 0), Lh=(17, -20, -6), Le=(.7, .3, -.6), Rh=(-17, 14, -17), Re=(-.8, .4, -.2), curl=(.5,), Rt=(8,))
for s, g in sided(1.0, [(0, WIND), (.5, dict(pel=(4, 3, -6.5), Rf=(-14, 32.5, 32))), (1, WIND)], base=WIND): CLIPS['WindUp_' + s] = g
KICK = [(0, dict(pel=(4, 0, -4), hip=(6, -14, 6), spine=(6, 18, -3), Lf=(10, -8, 8.2), Rf=(-14, 14, 15), Rr=(48, -14, 0), Lh=(20, -14, -6), Rh=(-16, 10, -18), Le=(.7, .3, -.6))),
        (.06, dict(pel=(3, -3, -2), hip=(-6, 12, 9), spine=(4, 4, -6), head=(12, 0, 0), Rf=(-15, -37, 15), Rr=(34, -8, 0), Lh=(24, 0, -2), Rh=(-20, 6, -12))),
        (.17, dict(pel=(1, -6, 1), hip=(-15, 26, 8), spine=(10, -18, -4), head=(8, -4, 0), Lf=(10, -9, 9.5), Lr=(12, 12, 0), Rf=(2, -50, 50), Rr=(12, 4, 0), Lh=(14, 12, -16), Rh=(-10, -20, -6))),
        (.30, dict(pel=(2, -4, -2), hip=(-4, 12, 4), Lf=(10, -8, 8.2), Lr=(0, 10, 0), Rf=(-7, -34, 22), Rr=(8, -4, 0), Lh=(12, 4, -22), Rh=(-12, -8, -20))),
        (.46, dict(pel=(0, 0, 0), hip=(0, 0, 0), spine=(0, 0, 0), head=(0, 0, 0), Lf=DEF['Lf'], Rf=DEF['Rf'], Rr=DEF['Rr'], Lh=DEF['Lh'], Rh=DEF['Rh'], Le=DEF['Le']))]
for s, g in sided(.46, KICK, base=WIND): CLIPS['Kick_' + s] = g
PASS = [(0, dict(pel=(4, 0, -4), hip=(4, -18, 4), Lf=(10, -6, 8.2), Rf=(-14, 10, 13), Rr=(-4, -62, 0), Rk=(-.9, -.8, 0), Lh=(16, -10, -16), Rh=(-14, 6, -20))),
        (.06, dict(pel=(4, -2, -4), hip=(0, 4, 5), Rf=(-12, -27, 12), Rr=(-8, -74, 0), Rk=(-1, -.9, 0))), (.14, dict(hip=(-3, 14, 5), Rf=(-6, -36, 17), Rr=(-10, -60, 0), Lh=(15, 4, -18), Rh=(-14, -10, -18))),
        (.34, dict(pel=(0, 0, 0), hip=(0, 0, 0), Lf=DEF['Lf'], Rf=DEF['Rf'], Rr=DEF['Rr'], Rk=DEF['Rk'], Lh=DEF['Lh'], Rh=DEF['Rh']))]
for s, g in sided(.34, PASS): CLIPS['Pass_' + s] = g
FLICK = [(0, dict(pel=(4, 2, -7), hip=(8, 0, 4), head=(16, 0, 0), Lf=(10, -4, 8.2), Rf=(-13, -25, 8), Rr=(16, -4, 0), Lh=(18, -6, -12), Rh=(-18, -6, -12))),
         (.08, dict(pel=(4, 1, -3), hip=(-6, 0, 5), head=(6, 0, 0), Rf=(-13, -36, 24), Rr=(-24, -4, 0), Rt=(12,), Lh=(22, -8, -2), Rh=(-22, -8, -2))),
         (.17, dict(pel=(4, 0, 2), hip=(-10, 0, 5), head=(-16, 0, 0), Lr=(10, 8, 0), Lf=(10, -4, 9.5), Rf=(-12, -37, 40), Rr=(-34, -4, 0), Lh=(22, -8, 6), Rh=(-22, -8, 6))),
         (.40, dict(pel=(0, 0, 0), hip=(0, 0, 0), head=(-8, 0, 0), Lr=DEF['Lr'], Lf=DEF['Lf'], Rf=DEF['Rf'], Rr=DEF['Rr'], Rt=(0,), Lh=DEF['Lh'], Rh=DEF['Rh']))]
for s, g in sided(.40, FLICK): CLIPS['Flick_' + s] = g
VOL = [(0, dict(pel=(3, 2, 0), hip=(-4, -34, 26), spine=(6, 26, 4), head=(8, 6, -14), Lf=(10, 8, 11), Lr=(30, 8, 0), Rf=(-30, 16, 38), Rr=(50, -30, 0), Rk=(-1, -.7, .3), Lh=(26, -8, 2), Rh=(-20, 12, -6))),
       (.06, dict(hip=(-10, 22, 32), spine=(8, 0, 2), Lf=(10, 14, 12), Rf=(-12, -52, 55), Rr=(40, 0, -20), Lh=(27, 4, 4), Rh=(-24, 4, 0))),
       (.18, dict(hip=(-12, 40, 26), spine=(10, -20, 0), Rf=(4, -48, 62), Rr=(24, 10, 0), Lh=(20, 16, -8), Rh=(-8, -24, 2))),
       (.42, dict(pel=(0, 0, 0), hip=(2, 6, 0), spine=(0, 0, 0), head=(0, 0, 0), Lf=(11, 6, 11), Rf=(-11, -4, 12), Rr=(16, -8, 0), Lr=(20, 8, 0), Rk=DEF['Rk'], Lh=(18, -4, -14), Rh=(-18, -4, -14)))]
for s, g in sided(.42, VOL, body=True, ground=False): CLIPS['Volley_' + s] = g
CLIPS['Header'] = move(.42, [(0, dict(hip=(-10, 0, 0), spine=(-26, 0, 0), head=(-16, 0, 0), Lf=(11, 24, 22), Rf=(-11, 24, 22), Lr=(50, 6, 0), Rr=(50, -6, 0), Lh=(15, -22, 4), Rh=(-15, -22, 4), curl=(.8,))),
       (.07, dict(hip=(10, 0, 0), spine=(26, 0, 0), head=(12, 0, 0), Lf=(11, -8, 14), Rf=(-11, -4, 14), Lr=(20, 6, 0), Rr=(20, -6, 0), Lh=(17, 12, -14), Rh=(-17, 12, -14))),
       (.18, dict(hip=(8, 0, 0), spine=(20, 0, 0), head=(6, 0, 0))), (.42, dict(hip=(0, 0, 0), spine=(0, 0, 0), head=(0, 0, 0), Lf=(11, 5, 11), Rf=(-11, -2, 11), Lh=(18, -4, -14), Rh=(-18, -4, -14), curl=(.35,)))], body=True, ground=False)
OVER = dict(pel=(0, 0, 8), hip=(-62, 0, 0), spine=(14, 0, 0), head=(18, 0, 0), Lf=(10, -33, 44), Lr=(20, 6, 0), Rf=(-11, -8, 13), Rr=(44, -6, 0), Lh=(26, 6, -8), Rh=(-26, 6, -8), curl=(.1,))
for s, g in sided(1.0, [(0, OVER), (.5, dict(hip=(-66, 0, 0), Lf=(10, -34, 47))), (1, OVER)], base=OVER, body=True, ground=False): CLIPS['Overhead_' + s] = g
BIKE = [(0, dict(pel=(0, 0, 10), hip=(-78, 0, 0), spine=(18, 0, 0), head=(26, 0, 0), Lf=(10, -32, 46), Rf=(-10, -30, 30), Rr=(40, -4, 0), Lh=(26, 6, -8), Rh=(-26, 6, -8))),
        (.06, dict(pel=(0, 0, 16), hip=(-106, 0, 0), spine=(24, 0, 0), head=(20, 0, 0), Lf=(10, -20, 22), Rf=(-9, -36, 90), Rr=(38, 0, 0))),
        (.16, dict(pel=(0, 0, 24), hip=(-150, 0, 0), Lf=(10, -14, 18), Rf=(-9, -26, 100), Rr=(30, 0, 0), Lh=(26, -4, 4), Rh=(-26, -4, 4))),
        (.34, dict(pel=(0, 0, 26), hip=(-242, 0, 0), spine=(34, 0, 0), head=(20, 0, 0), Lf=(10, -20, 34), Rf=(-10, -24, 40), Rr=(20, -4, 0), Lh=(18, -14, -10), Rh=(-18, -14, -10))),
        (.52, dict(pel=(0, 0, 8), hip=(-330, 0, 0), spine=(18, 0, 0), Lf=(12, -10, 14), Rf=(-12, -14, 16), Lh=(24, -6, 2), Rh=(-24, -6, 2))),
        (.66, dict(pel=(0, 0, 0), hip=(-360, 0, 0), spine=(4, 0, 0), head=(0, 0, 0), Lf=(12, 0, 11), Rf=(-12, -2, 11), Rr=(10, -8, 0), Lh=(22, -4, -8), Rh=(-22, -4, -8)))]
for s, g in sided(.66, BIKE, base=OVER, body=True, ground=False): CLIPS['Bicycle_' + s] = g
SLIDE = [(0, dict(pel=(0, 4, -14), hip=(-14, 0, 0), Rf=(-10, -28, 14), Rr=(-10, -6, 0), Lf=(13, 6, 10))),
         (.09, dict(pel=(0, 10, -41), hip=(-48, -14, -8), spine=(30, 10, 6), head=(18, 6, 0), Rf=(-9, -41, 9), Rr=(-14, -6, 0), Rk=(-.2, -.4, 1), Lf=(17, -2, 9), Lr=(24, 60, 0), Lk=(1, -.5, .45), Lh=(20, 18, -10), Le=(.4, .6, .5), Rh=(-20, -14, 6), curl=(.1,))),
         (.40, dict(pel=(0, 8, -42), hip=(-54, -16, -10), spine=(34, 10, 6), Rf=(-9, -43, 9), Rr=(-18, -6, 0), Lf=(17, -4, 9))),
         (.60, dict(pel=(2, -2, -28), hip=(12, 0, 0), spine=(22, 0, 0), head=(-4, 0, 0), Rf=(-11, 14, 10), Rr=(46, -6, 0), Rk=(-.2, -1, 0), Lf=(12, -16, 8.2), Lr=(0, 8, 0), Lk=DEF['Lk'], Lh=(12, -16, -18), Le=DEF['Le'], Rh=(-10, -8, -24))),
         (.80, dict(pel=(0, 0, 0), hip=(0, 0, 0), spine=(0, 0, 0), head=(0, 0, 0), Rf=DEF['Rf'], Rr=DEF['Rr'], Lf=DEF['Lf'], Lh=DEF['Lh'], Rh=DEF['Rh'], curl=(.35,)))]
for s, g in sided(.80, SLIDE): CLIPS['Slide_' + s] = g
CLIPS['Dive'] = move(.92, [(0, dict(pel=(0, 0, -10), hip=(30, 0, 0), spine=(8, 0, 0), Lf=(11, 4, 12), Rf=(-11, 8, 12), Lh=(12, -26, 4), Rh=(-12, -26, 4))),
        (.10, dict(pel=(0, -4, -20), hip=(66, 0, 0), spine=(4, 0, 0), head=(-34, 0, 0), Lf=(10, 12, 10), Rf=(-10, 16, 14), Lr=(56, 6, 0), Rr=(56, -6, 0), Lh=(7, -9, 28), Rh=(-7, -9, 28), Le=(1, .2, .2), Re=(-1, .2, .2), curl=(0,))),
        (.28, dict(pel=(0, -4, -38), hip=(80, 0, 0), spine=(-6, 0, 0), head=(-42, 0, 0), Lf=(10, 12, 13), Rf=(-10, 18, 18))), (.52, dict(pel=(0, -4, -45), hip=(86, 0, 0), spine=(-10, 0, 0), head=(-44, 0, 0), Lf=(10, 4, 10), Rf=(-10, 6, 11))),
        (.72, dict(pel=(0, 2, -30), hip=(48, 0, 0), spine=(10, 0, 0), head=(-20, 0, 0), Lf=(11, -26, 30), Rf=(-11, -8, 14), Lr=(20, 6, 0), Rr=(40, -6, 0), Lh=(10, -22, -14), Rh=(-10, -22, -14), Le=DEF['Le'], Re=DEF['Re'])),
        (.92, dict(pel=(0, 0, 0), hip=(0, 0, 0), spine=(0, 0, 0), head=(0, 0, 0), Lf=DEF['Lf'], Rf=DEF['Rf'], Lr=DEF['Lr'], Rr=DEF['Rr'], Lh=DEF['Lh'], Rh=DEF['Rh'], curl=(.35,)))], body=True)
CLIPS['Stumble'] = move(.55, [(0, dict(hip=(8, 0, 8))), (.10, dict(pel=(4, -4, -5), hip=(26, 14, 16), spine=(12, 0, 8), head=(-14, 0, -8), Lf=(22, -14, 8.2), Rf=(-8, 16, 18), Rr=(40, 0, 0), Lh=(26, -8, 4), Rh=(-24, 4, 10), curl=(0,))),
        (.26, dict(pel=(-5, -2, -7), hip=(18, -12, -16), spine=(8, 0, -10), head=(-10, 0, 8), Lf=(13, 12, 14), Lr=(30, 8, 0), Rf=(-22, -12, 8.2), Rr=(0, -14, 0), Lh=(24, 2, 12), Rh=(-26, -10, 2))),
        (.55, dict(pel=(0, 0, 0), hip=(4, 0, 0), spine=(0, 0, 0), head=(0, 0, 0), Lf=DEF['Lf'], Rf=DEF['Rf'], Lr=DEF['Lr'], Rr=DEF['Rr'], Lh=DEF['Lh'], Rh=DEF['Rh'], curl=(.35,)))])
UP = dict(Lh=(13, -6, 27), Rh=(-13, -6, 27), Le=(1, .3, 0), Re=(-1, .3, 0))
hop = lambda t, tw: [(t, dict(pel=(0, 0, -13), hip=(14, 0, 0), spine=(14, tw * .5, 0), head=(-8, 0, 0), Lf=(12, 0, 8.2), Rf=(-12, 0, 8.2), Lr=(0, 10, 0), Rr=(0, -10, 0), Lh=(12, 8, -24), Rh=(-12, 8, -24), Le=DEF['Le'], Re=DEF['Re'])),
        (t + .16, dict(pel=(0, 0, 14), hip=(-6, tw, 0), spine=(-10, 0, 0), head=(-14, 0, 0), Lf=(11, 6, 24), Rf=(-11, 4, 22), Lr=(40, 8, 0), Rr=(40, -8, 0), **UP)),
        (t + .30, dict(pel=(0, 0, 27), hip=(-10, tw * 1.4, 0), spine=(-14, 0, 0), Lf=(15, 20, 47), Rf=(-15, 20, 47), Lr=(56, 10, 0), Rr=(56, -10, 0), Lh=(15, -4, 28), Rh=(-15, -4, 28))),
        (t + .46, dict(pel=(0, 0, 4), hip=(-2, tw * .6, 0), Lf=(12, 2, 10), Rf=(-12, 2, 10), Lr=(20, 10, 0), Rr=(20, -10, 0), Lh=(20, -6, 20), Rh=(-20, -6, 20)))]
CHEER = hop(0, 0)[:1] + hop(0, 24)[1:] + hop(.60, -24) + hop(1.2, 0) + [(1.80, dict(pel=(0, 0, -6), hip=(8, 0, 0), spine=(6, 0, 0), Lf=(15, 0, 8.2), Rf=(-15, 0, 8.2), Lr=(0, 16, 0), Rr=(0, -16, 0), Lh=(18, -10, -10), Rh=(-18, -10, -10))),
        (2.05, dict(pel=(0, 0, 0), hip=(-10, 0, 0), spine=(-12, 0, 0), head=(-10, 0, 0), Lh=(23, -4, 17), Rh=(-23, -4, 17))), (2.5, dict(pel=(2, 0, -1), hip=(-10, 0, 5), Lh=(23, -6, 19), Rh=(-24, -2, 15))), (3.0, dict(pel=(-2, 0, -1), hip=(-10, 0, -5), Lh=(24, -2, 15), Rh=(-23, -6, 19))), (3.5, dict(pel=(0, 0, 0), hip=(-8, 0, 0), Lh=(23, -4, 17), Rh=(-23, -4, 17)))]
CLIPS['Celebrate'] = move(3.5, CHEER, base=dict(curl=(.9,)))
HANDS = dict(Lh=(17, -3, 23), Rh=(-17, -3, 23), Le=(1, -.2, -.3), Re=(-1, -.2, -.3))   # palms to the sides of a very large head
CLIPS['Despair'] = move(3.5, [(0, {}), (.35, dict(pel=(0, 2, -3), hip=(-4, 0, 0), spine=(-8, 0, 0), head=(-14, 0, 0), curl=(.2,), **HANDS)), (1.0, dict(spine=(-6, 6, 0), head=(-4, 16, 0))), (1.5, dict(spine=(2, -6, 0), head=(6, -16, 0))), (1.9, dict(pel=(0, 2, -4), hip=(8, 0, 0), spine=(12, 0, 0), head=(4, 0, 0), **HANDS)),
        (2.4, dict(pel=(0, 4, -9), hip=(20, 0, 0), spine=(20, 0, 0), head=(2, 0, 0), Lh=(4, -14, -25), Rh=(-4, -14, -25), Le=(1, .4, 0), Re=(-1, .4, 0))), (3.0, dict(pel=(0, 4, -10), spine=(22, 0, 0), head=(3, 8, 0))), (3.5, dict(pel=(0, 4, -9), spine=(20, 0, 0), head=(2, -6, 0)))])
CROUCH = dict(pel=(0, 6, -21), hip=(30, 0, 0), spine=(16, 0, 0), head=(-26, 0, 0), Lf=(12, 0, 8.2), Rf=(-12, 0, 8.2), Lh=(14, 19, -16), Rh=(-14, 19, -16), Le=(.8, .2, .5), Re=(-.8, .2, .5), curl=(.7,))
CLIPS['JumpCharge'] = move(1.0, [(0, CROUCH), (.5, dict(pel=(0, 6, -22.5))), (1, CROUCH)], base=CROUCH)
RISE = dict(pel=(0, 0, 0), hip=(-4, 0, 0), spine=(-6, 0, 0), head=(-8, 0, 0), Lf=(11, 8, 13), Lr=(48, 6, 0), Rf=(-11, -13, 30), Rr=(34, -6, 0), Lh=(16, -10, 22), Rh=(-18, -4, 12), curl=(.5,))
CLIPS['Rise'] = move(1.0, [(0, RISE), (.5, dict(Rf=(-11, -14, 32))), (1, RISE)], base=RISE, body=True, ground=False)
FALL = dict(hip=(8, 0, 0), spine=(4, 0, 0), head=(6, 0, 0), Lf=(13, -4, 15), Lr=(18, 8, 0), Rf=(-13, 8, 19), Rr=(34, -8, 0), Lh=(24, -4, 8), Rh=(-24, -4, 8), curl=(.1,))
CLIPS['Fall'] = move(.5, [(0, FALL), (.25, dict(Lh=(25, -2, 12), Rh=(-25, -6, 4))), (.5, FALL)], base=FALL, body=True, ground=False)
CLIPS['Land'] = move(.36, [(0, dict(pel=(0, 0, -4), Lf=(12, 0, 8.2), Rf=(-12, 0, 8.2), Lh=(22, -4, 0), Rh=(-22, -4, 0))), (.08, dict(pel=(0, 4, -18), hip=(20, 0, 0), spine=(14, 0, 0), head=(-14, 0, 0), Lh=(18, -8, -14), Rh=(-18, -8, -14))), (.36, dict(pel=(0, 0, 0), hip=(0, 0, 0), spine=(0, 0, 0), head=(0, 0, 0), Lh=DEF['Lh'], Rh=DEF['Rh']))])
GUARD = dict(pel=(0, 4, -10), hip=(14, 0, 0), spine=(12, 0, 0), head=(-16, 0, 0), Lf=(15, 0, 8.2), Rf=(-15, 0, 8.2), Lh=(20, -10, -8), Rh=(-20, -10, -8), Le=(.8, .4, -.5), Re=(-.8, .4, -.5), curl=(.1,))
CLIPS['Guard'] = move(1.0, [(0, GUARD), (.5, dict(pel=(0, 4, -11.5))), (1, GUARD)], base=GUARD)
