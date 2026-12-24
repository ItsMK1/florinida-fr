// 0.7.0 Test #1: running tackle -> prone cuff -> optional mid-cuff escape.
// Clips and hashes: Arrest previews/Arrest clips.csv rows 0003-0006 (prone_arrest
// v1/v2), 0066-0067 (prone_breakout_v4) and 0098-0113 (running tackles).
// Durations: "Tackle and cuffing - dev handoff/01 - Tackles.csv". Escape timing:
// "Mid-cuff breakout - developer tables/mid-cuff.json" (A1/A2 -> B4); the CSV's
// escape-at-tackle (prone_breakout_v6) is obsolete and not used.
// No verified synchronized-scene or start-phase API exists for this build. Both
// roles start on the same tick from one shared, fitted layout, are confirmed with
// the play check and GET_ENTITY_ANIM_CURRENT_TIME, and are never re-placed while
// playing, except one synchronized restart of both roles on their staged marks at the first
// check (start skew). Mid-cuff bridge: f78bc0fa:003105-003157 and 08d17348:8f5cd9 call
// PLAY_ENTITY_SCRIPTED_ANIM with payload +8 = 0.241/0.157/0.1/0.2 and +0xc = 0.
// After the 8-byte header those are Params::field10 (as float) and field14: a
// start phase and a hold candidate, not a verified guarantee. The bridge requests
// V4 held at frame 9 with a 0.4 s blend, then reads both phases and decides.
bool underTreatment(Ped p); // patrol.cpp, after responders.inc
struct Tackle {
    static constexpr uint64_t running=0xE890D75D3AD79003ull,sprinting=0xD3F03E97A81BA832ull,
        phase=0x61D7758C9D8ADFC7ull;
    // gameplay@grapple@unarmed@arrest_pt2@noncombat and ..@combat.
    static constexpr unsigned runDict=0x2002eddcu,proneDict=0x5cc66499u;
    // Frame-0 OH_Mover on each ATT (MK, ArrestHandoffs all.glb): the subject's
    // origin in the officer's frame (x right = GLB X, y forward = -GLB Z) and turn
    // (qy,qw). vicX/vicY: the officer in the subject's frame, from each _vic,
    // kept only to check the reciprocal (tests/tackle.inc).
    struct Clip { unsigned att,vic; int ms; float x,y,qy,qw,vicX,vicY; const char* name; };
    // Index = sector, clockwise from the subject's front in 45 degree steps.
    static constexpr Clip tackles[8]{
        {0xd9478144u,0x7fbd7064u,3300,.247798f,5.913110f,-.997652f,-.068489f,-.562806f,5.891474f,"front"},
        {0xe1af5ddbu,0x9476f335u,4533,-2.193384f,7.670944f,.957770f,-.287534f,2.394564f,7.610546f,"right_45"},
        {0xfa243f5fu,0x19d115b8u,3867,-4.489891f,4.117616f,-.725521f,.688200f,3.874999f,4.700862f,"right"},
        {0x6192724cu,0xce1372f5u,3200,-1.712788f,2.095283f,-.456106f,.889926f,2.701066f,.167825f,"backright_135"},
        {0xeba60bb8u,0x37811b62u,3900,-.434127f,1.641918f,-.052994f,.998595f,.605174f,-1.586840f,"back"},
        {0xc506e12au,0xb83cf61au,3900,1.432191f,2.274367f,.333264f,.942833f,-2.543343f,-.869049f,"backleft_135"},
        {0x5161d3cdu,0xea4c5e11u,4033,3.067338f,3.375965f,.668455f,.743752f,-3.683544f,2.690207f,"left"},
        {0xcddbd9d5u,0x14826526u,3400,1.874269f,5.150899f,.914669f,.404203f,-2.546734f,4.853731f,"left_45"}};
    // Measured mid-clip layouts (MK, Arrest previews/Cache/ArrestHandoffs-1797518171372/all.glb, OH_Mover
    // node 529 per-pair channels at 30 fps; same axes as the frame-0 rows above). Inside a front or
    // side clip's own span, the frame whose officer-subject gap matches is started on both roles at
    // frame/last (the start phase verified by the Test 6 V4 bridge), for the remaining duration.
    // Back clips are short already and have none. Height 0 at every listed frame.
    struct Entry { unsigned sector; int frame,last; float gap,x,y,qy,qw,vicX,vicY; };
    static constexpr Entry entries[]{
        {0,8,99,4.59f,.35055f,4.57666f,-.995789f,-.091671f,-.49054f,4.56384f},
        {0,10,99,4.10f,.99402f,3.97295f,-.983848f,-.179006f,-.46953f,4.06846f},
        {0,12,99,3.70f,1.41421f,3.41626f,-.967682f,-.252173f,-.43391f,3.67192f},
        {0,14,99,3.16f,1.63777f,2.70506f,-.946183f,-.323632f,-.36234f,3.14138f},
        {0,16,99,2.55f,1.50011f,2.05870f,-.933603f,-.358309f,-.26275f,2.53365f},
        {0,18,99,2.06f,1.20926f,1.66658f,-.933603f,-.358309f,-.21650f,2.04775f},
        {0,20,99,1.59f,.92711f,1.29491f,-.933603f,-.358309f,-.17743f,1.58263f},
        {0,22,99,1.09f,.64225f,.88091f,-.933603f,-.358309f,-.11216f,1.08447f},
        {7,8,102,4.26f,1.50532f,3.98934f,.908763f,.417314f,-2.04585f,3.74105f},
        {7,10,102,3.69f,1.92803f,3.14937f,.862597f,.505891f,-1.80773f,3.22000f},
        {7,12,102,3.29f,2.21867f,2.43586f,.808971f,.587848f,-1.63199f,2.86227f},
        {7,14,102,2.63f,2.06824f,1.63074f,.755656f,.654969f,-1.31995f,2.27914f},
        {7,16,102,2.16f,1.70028f,1.33927f,.755656f,.654969f,-1.08390f,1.87342f},
        {7,18,102,1.66f,1.26997f,1.07135f,.755967f,.654610f,-.87859f,1.41016f},
        {7,20,102,1.37f,.96630f,.96720f,.775241f,.631665f,-.75219f,1.14165f},
        {6,0,121,4.56f,3.06734f,3.37597f,.668455f,.743752f,-3.68354f,2.69021f},
        {6,4,121,4.28f,2.86163f,3.18504f,.668455f,.743752f,-3.47180f,2.50603f},
        {6,8,121,3.73f,2.48661f,2.77534f,.664880f,.746950f,-3.04475f,2.14836f},
        {6,10,121,3.35f,2.65582f,2.04024f,.585607f,.810595f,-2.77122f,1.88050f},
        {6,12,121,2.96f,2.62454f,1.37176f,.510686f,.859767f,-2.46023f,1.64852f},
        {6,14,121,2.60f,2.46966f,.79735f,.441827f,.897100f,-2.13776f,1.47150f},
        {6,16,121,2.24f,2.18598f,.49396f,.406698f,.913563f,-1.82978f,1.29391f},
        {6,18,121,1.93f,1.86558f,.47514f,.406698f,.913563f,-1.60149f,1.06830f},
        {6,20,121,1.59f,1.51401f,.47617f,.406698f,.913563f,-1.36692f,.80646f},
        {6,22,121,1.21f,1.11238f,.47987f,.406698f,.913563f,-1.10090f,.50556f},
        {1,14,136,4.50f,1.59139f,4.20976f,.999911f,.013306f,1.47958f,4.25032f},
        {1,16,136,3.98f,1.34012f,3.74439f,.999986f,.005250f,1.30172f,3.75804f},
        {1,18,136,3.48f,1.09339f,3.30062f,.999996f,-.002808f,1.11137f,3.29457f},
        {1,20,136,2.99f,.86927f,2.85771f,.999946f,-.010377f,.92857f,2.83892f},
        {1,22,136,2.48f,.66631f,2.38832f,.999835f,-.018192f,.75289f,2.36244f},
        {1,24,136,1.93f,.49134f,1.86476f,.999523f,-.030886f,.60547f,1.83088f},
        {1,26,136,1.48f,.50880f,1.39463f,.999792f,.020388f,.45119f,1.41424f},
        {1,28,136,1.02f,.53415f,.86607f,.992684f,.120740f,.31104f,.96880f},
        {2,8,116,4.69f,-3.34772f,3.28198f,-.725521f,.688200f,3.10085f,3.51621f},
        {2,10,116,4.22f,-3.01859f,2.95295f,-.725521f,.688200f,2.78962f,3.17021f},
        {2,12,116,3.75f,-2.44203f,2.84054f,-.761877f,.647721f,2.41144f,2.86658f},
        {2,14,116,3.30f,-1.69777f,2.83135f,-.828528f,.559948f,1.99448f,2.63085f},
        {2,16,116,2.90f,-1.03952f,2.70462f,-.885656f,.464343f,1.63355f,2.39315f},
        {2,18,116,2.57f,-.43722f,2.53415f,-.931671f,.363303f,1.39399f,2.16101f},
        {2,20,116,2.09f,.06129f,2.08680f,-.965718f,.259595f,1.09957f,1.77464f},
        {2,22,116,1.72f,.03303f,1.71622f,-.965718f,.259595f,.88927f,1.46827f},
        {2,24,116,1.34f,-.00244f,1.33985f,-.965718f,.259595f,.66990f,1.16038f}};
    // Test 10 13:15:53 follow-up: left_45 OH_Mover frames 21-35 (all.glb, ATT/VIC x,-z, frame/102, frame 20
    // matches entries[]). Continuation reads only (authoredAt), never staging: gap, qy, qw unused here.
    static constexpr Entry trail[]{
        {7,21,102,0,.731377f,.916307f,0,1,-.670439f,.961789f},
        {7,22,102,0,.451927f,.824702f,0,1,-.579262f,.740825f},
        {7,23,102,0,.167806f,.670794f,0,1,-.488767f,.489091f},
        {7,24,102,0,.034760f,.554514f,0,1,-.441333f,.337505f},
        {7,25,102,0,-.051476f,.453553f,0,1,-.410439f,.199659f},
        {7,26,102,0,-.123266f,.377165f,0,1,-.389798f,.074075f},
        {7,27,102,0,-.176485f,.323086f,0,1,-.363688f,-.056731f},
        {7,28,102,0,-.222426f,.286382f,0,1,-.328967f,-.152452f},
        {7,29,102,0,-.254357f,.269418f,0,1,-.302584f,-.213995f},
        {7,30,102,0,-.263481f,.261296f,0,1,-.276201f,-.247718f},
        {7,31,102,0,-.249144f,.262530f,0,1,-.257064f,-.254758f},
        {7,32,102,0,-.229052f,.266231f,0,1,-.242437f,-.254190f},
        {7,33,102,0,-.218082f,.277335f,0,1,-.235739f,-.262479f},
        {7,34,102,0,-.206678f,.299234f,0,1,-.240660f,-.272585f},
        {7,35,102,0,-.198424f,.320618f,0,1,-.229177f,-.299496f}};
    // Each role moves at most dirWindow / 2 onto a measured entry; the rows are <= .6 m apart.
    static constexpr float dirWindow=.5f;
    static Clip entryClip(const Entry& e){
        const auto& c=tackles[e.sector];
        return {c.att,c.vic,c.ms,e.x,e.y,e.qy,e.qw,e.vicX,e.vicY,c.name};
    }
    // prone_arrest_v1 (alternate) and v2 (preferred) share one layout.
    static constexpr Clip cuffs[2]{
        {0xd57a4a4au,0x5db40b66u,12233,-.326963f,.384254f,-.358376f,.933577f,.500098f,-.066743f,"prone_arrest_v1"},
        {0x25c329d9u,0x746cdc7du,11333,-.326963f,.384254f,.358379f,-.933576f,.500125f,-.066775f,"prone_arrest_v2"}};
    static constexpr Clip escape{0xcf1eab7fu,0xd50ea890u,4533,-.326963f,.384254f,-.358376f,.933577f,.500098f,-.066743f,"prone_breakout_v4"};
    // mid-cuff.json: A1 frame 40, A2 frame 57 -> B4 frame 9, 0.4 s bridge.
    static constexpr int cutMs[2]{1333,1900};
    static constexpr float cutPhase[2]{.1089918f,.1676471f};
    static constexpr float bridge=.4f,frame9=.0661765f,heldBand=.02f;
    static constexpr ULONGLONG bridgeMs=400;
    static constexpr float entryWindow=.75f,proneWindow=1.f,maxReach=8.75f;
    static constexpr float maxTurn=1.396263f; // 80 degrees, either role
    // 0.7.0 Test 10: five of nine pre-play refusals were officer turns of 91-179 deg at .71-2.22 m: the
    // officer had run past the subject and faced away. Staging only sets the officer's heading (stage()
    // reads it back), so close staging may turn the officer any amount; the subject keeps its limits.
    // The prone fit keeps maxTurn for both.
    // Follow-up: only within close placement, gap <= overrunGap (the back clip's 1.70 m span plus
    // entryWindow, the shortest full start's reach; Test 10 max 2.22 m). Farther, maxTurn as before.
    static constexpr float anyTurn=3.1416f,overrunGap=1.70f+entryWindow;
    static float officerLimit(float gap){return gap<=overrunGap?anyTurn:maxTurn;}
    // 0.7.0 Test #4 19:32:23: a standing subject 1.90 m in front was pivoted 145 deg onto the
    // back clip. Close staging now moves each role at most 0.5 m (closeWindow / 2) and turns a
    // standing subject at most 100 deg; otherwise it refuses at once instead of waiting for
    // the running officer to collide (19:33:14 ended "subject not upright"). Moving subjects keep
    // maxTurn and may still wait for a shorter layout.
    // 0.7.0 Test #5 21:13:04: requested at 1.91 m (back-right fits), staged at 1.26 m after the
    // running officer closed while the clips streamed; with 0.5 m per role only "back" (110 deg
    // pivot) remained. 21:13:09: a fleeing subject requested at 0.62 m was "out of reach" (< 0.5 m)
    // at entry. Close staging now allows 0.75 m per role (closeWindow / 2) for standing and moving
    // subjects alike, and entry accepts a gap down to minEntry. The chase may take chaseMs once
    // the clips are ready instead of the 2.5 s streaming limit.
    static constexpr float closeWindow=1.5f,stillTurn=1.745329f,minEntry=.15f;
    static constexpr ULONGLONG streamMs=2500,chaseMs=6000;
    // The same trace: officer phase .093, subject .009 at the first check, subject in the officer's
    // frame -.43 +.68 against the authored -.43 +1.64: the officer had run .96 m along its own
    // path. At the first check, a leader more than skewMax ahead that is still on its staged
    // path (forward at most resyncAlong, sideways/heading/other role within resyncSide) while
    // the other has barely started (resyncLag) sends both back to the staged marks. The path is
    // rechecked and both restart on one tick, once. Anything else ends with no cuffs.
    // Its end: officer .000 (stopped), subject .921, then a mirrored prone pose (subject .61 -.73
    // in the officer's frame against -.33 +.38; turns 179 / 157). A coherent mirrored end slides
    // both about their midpoint into the authored layout (at most mirrorMove each, each turning
    // at most half of mirrorTurn) instead of turning both ~180 deg, if the moves are clear.
    static constexpr float skewMax=.05f,resyncLag=.03f,resyncAlong=1.2f,resyncSide=.2f,settledPhase=.97f;
    static constexpr float mirrorMove=.85f,mirrorTurn=.5236f;
    static constexpr ULONGLONG dropCheckMs=100; // per-tick subject-loss reads start this long after play
    static constexpr ULONGLONG settleMs=500;
    // 0.7.0 Test 6 (log 22:38-22:55Z), 28 N presses, 2 cuffed:
    // - 8 of 15 starts lost the NPC clip with the officer's still playing, 6 before the first check.
    //   The pair clips (native-custody.inc, Test 14) stop an ambient item interaction or scenario
    //   before placing a subject; the tackle did not. It now does, once, at the keypress, and
    //   stages only once that settled (at most ambientMs). A subject clip dropped at the first check
    //   with both still on their staged marks gets one synchronized restart (shares `resynced`).
    // - 22:49:48: handoff read officer .000 and subject .633 twice: the subject was stalled, not
    //   late. A stalled role past takeoverPhase hands over to the prone fit (which still checks
    //   the geometry); a role still advancing gets its remaining authored time, at most extendMs.
    // - 22:54:30: prone fit refused at 1.16 m for .50 (.32 m per role). proneWindow is now 1.0
    //   (at most .5 m each) with each slide checked; 22:52:39 (2.69 m) stays refused, no far warp.
    // - 22:50:52 / 22:53:25: V4 requested held at frame 9 (hold 0) read exactly .0662 on both roles,
    //   so the start phase works; the restart that resumed it dropped the officer's clip both times.
    //   The bridge now requests V4 from frame 9 playing (hold 1): no restart when it advances.
    // - 22:52:20: the prone cuff was completed on the timer while the NPC was still in its ground
    //   motion and both clips were stopped. Completion now waits for both phases to settle (at most
    //   extendMs, else no cuffs) and never stops a subject clip that is still playing.
    // - "subject in officer frame ... expected" compares a frame-0 layout with a pose ~.1 (or 1.0)
    //   into the clip: log only. Decisions compare live poses only with the next clip's frame 0.
    //   Prone starts measured within .04 m of it (22:50:50, 22:52:09, 22:53:23, 22:54:49).
    // - Staging keeps the keypress sector where it fits (full start, or inside its span a measured
    //   entry frame of the same clip, see entries[]), then tries the sector the officer is in now,
    //   and only then a shorter rear clip. A measured entry that reads back as a frame-0 start at
    //   the first check is ended (wrong contact point); restarts reuse the same start phase.
    static constexpr ULONGLONG ambientMs=600,extendMs=1500;
    static constexpr float takeoverPhase=.6f,stallBand=.005f;
    // Test 11: three V2 successes left the officer standing frozen through the prone cuff's tail. Without
    // a resist, with both roles confirmed playing in step near the end, the officer's clip is stopped
    // once cuffTrimMs before finish and controls return; the subject finishes and the cuffs are applied
    // exactly as before (not earlier). Unreadable or lagging phases keep the full-length path.
    static constexpr ULONGLONG cuffTrimMs=2000;
    // Shorten the standing pause by two seconds. Measured in all.glb (v2): the
    // subject's hands meet at 2.75-3.0 s and stay .11-.18 m apart, the officer's hands leave at 5.5 s and they stand
    // from 6.0 s to the end at 11.33 s. So a cuff without a resist ends cuffSkipMs before the clip does, and
    // everything timed from its end moves with it: the officer is free at 7.33 s, the cuffs are applied at 9.33 s. The
    // subject's clip is left to play out. Zero only in tests of the full-length timing.
    static inline ULONGLONG cuffSkipMs=2000;
    static float cuffShare(ULONGLONG ms,const Clip& c){return static_cast<float>(ms)/static_cast<float>(c.ms);}
    static float cuffSettled(const Clip& c){return settledPhase-cuffShare(cuffSkipMs,c);}
    // R9: one of five cuffs lost the subject's clip 735 ms after that release, at .888 with 1254 ms left. See
    // resumeSubject(): one replay of the subject's clip only, from its last proven phase, while fresh and in place.
    // R10: resumeAdvance (23 ms of v2) past the resumed phase confirms it; reading that phase back does not.
    static constexpr float resumeDrift=.25f,resumeReach=5.f,resumeAdvance=.002f;
    static constexpr ULONGLONG resumeFresh=350;
    // 0.7.0 Test 7 (log 00:37:04-00:39:20Z): 7 starts, every one lost the subject's clip with the
    // officer's still playing. Five at the first check (phase .24-.30 on measured entries, subject .26-.98
    // m off its mark), one after both were seen at .094 (back, 00:37:50), one ~3 s in after both read
    // .271 at contact (right_45, 00:39:17-20). Only two (00:37:09, 00:37:59) share a second with a Field
    // "casualty acquired", whose "in custody 1" need not be this subject. The log never read
    // IS_PED_RAGDOLL, so a knockdown is unproven. The proven pair cuffs start only on a frozen
    // (hands-up), near-still subject; tackle subjects are ambient or fleeing AI. Unproven either way:
    // loss lines now read IS_PED_RAGDOLL, IS_PED_FLEEING (Native-reference.csv:627/599, corroborated),
    // posture, both phases and time left. Precaution only: no ragdoll from the officer's impact
    // from the keypress, none at all while our clips play (SET_PED_CAN_RAGDOLL /
    // _FROM_PLAYER_IMPACT, :1053/:1054, corroborated), subject only, each restored by release() only if
    // this attempt changed it.
    // shortcut: no getter exists, so release() restores TRUE (the ambient default); a subject another
    // script made ragdoll-proof gets ragdoll back. Upgrade if a CAN_PED_RAGDOLL read is verified.
    static constexpr uint64_t canRagdoll=0xA95AB1D54ED7C88Full,impactRagdoll=0x16F545DA2066C11Aull,
        fleeing=0xC7E07B7D44331FF4ull;
    // 0.7.0 Test 8: the pair was placed and started on one tick, never read back (the pair cuffs read
    // both frames back first, native-custody.inc:1195, and hold still under the guard, :1225). Test 7
    // back: phases matched (.094) with the subject at .48 1.47 in the officer's frame against -.43
    // 1.64; Test 8: an officer dived alone into a hedge. stage(): place, run game frames under guard()
    // (controls off, capsules apart), read both frames back against the clip's layout; wait out
    // residual sprint (pair cuff speed gate) and re-place within placeReach on a clear path, at most
    // placeTries placements and stageFrames frames. Only a held layout is played; else no clips.
    static constexpr float placeTolerance=.15f,placeReach=.5f,settleSpeed=.25f;
    static constexpr unsigned placeTries=2,stageFrames=8;
    // Body-height path: rays at 1.0 m on the centre line and +/- bodyHalf beside it (the .4 m centre
    // ray misses a trunk or hedge off the line). shortcut: the same world LOS probe and flag as
    // custodyWall; whether this build's foliage collides with it is unverified (no local flag docs).
    static constexpr float bodyHalf=.3f,bodyRise=.6f;
    // Placing (6) only inside stage(); appended so logged step numbers stay as they were.
    enum class Step { None, Loading, Tackling, Cuffing, Bridging, Escaping, Placing };
    enum class Result { Running, Cuffed, Escaped, Failed };
    Step step=Step::None;
    Ped actor{},subject{};
    // cuffs[] index: 1 = prone_arrest_v2, always used in play. 0 = the v1
    // alternate, reachable only by setting this before begin() (tests).
    // release() keeps it; no config key.
    unsigned sector=0,cuff=1;
    unsigned dict=0,first=0,second=0;
    bool resists=false,seen=false,retained=false,loaded=false,bridgeSampled=false,resynced=false,extended=false;
    bool impactOff=false,ragdollOff=false,eventsBlocked=false; // what this attempt changed on the subject; release() undoes only that
    ULONGLONG startBy=0,chaseBy=0,finish=0,checkAt=0,cutAt=0,lastSeen=0,bridgeEnd=0,settleBy=0,ambientBy=0;
    float waitPhase=-1.f; // the lagging role's phase when a settle wait began
    float stagedMiss=0.f;unsigned stagedPlacements=0,stagedFrames=0; // the last stage() read-back
    bool subjectCleared=false; // the last clearTask() before staging or the restart
    // Test 10: earlyEnd: the officer's tackle clip ended past takeoverPhase, handed over once (logged once).
    // reacquired: the one V4 officer reacquisition. rejoinPending: one role was replayed from the other's
    // phase; the next confirmation must read both within skewMax.
    bool earlyEnd=false,reacquired=false,rejoinPending=false;
    bool officerFreed=false; // the prone cuff's officer clip was stopped cuffTrimMs early (see cuffTrimMs)
    // Since that release: the subject's phase then, its furthest phase read playing and where, a phase that
    // went back, and the start phase of the one resume (-1: unused). rejoinPending: resume not confirmed yet.
    float freedPhase=-1.f,proven=-1.f,resumeFrom=-1.f;
    Vector3 provenSpot{};
    bool rewound=false;
    ULONGLONG stagedMs=0; // time stage() yielded; the clip starts that much later than the tick's now
    // The tick clock advance() is given (patrol: GetTickCount64). Tests set a simulated one.
    static inline ULONGLONG (*clock)()=nullptr;
    static ULONGLONG tickNow(){return clock?clock():GetTickCount64();}
    // The running tackle as staged: tackles[sector] from frame 0, or a measured entry (entryFrom > 0).
    Clip tackleClip{};
    float entryFrom=0.f;
    ULONGLONG startedAt=0;
    // Measured entries in use. Kept by release(); false only in tests of the rear-clip fallback.
    bool directional=true;
    const char* reason="";
    // Test 9 investigation, read-only, no extra log lines: both roles' playback is read every tick
    // while our clips play and folded into the existing drop and end lines. firstMs: from the last
    // start() to the first tick the role read playing (-1 never, i.e. not a drop); moved: the last
    // phase that still advanced, kept across a restart; stalls: episodes over 200 ms playing with no
    // phase change, with the phase of the latest.
    struct Role { long long firstMs=-1; float moved=-1.f,last=-1.f,stallPhase=-1.f; ULONGLONG movedAt=0; unsigned stalls=0; bool playing=false,stalled=false; };
    Role traced[2]{}; // officer, subject
    ULONGLONG keyAt=0;
    unsigned starts=0;
    const char* guardNote=""; // which native-interaction read ended the attempt
    ULONGLONG officerFellAt=0,officerLostAt=0; // breakout: first tick the officer read ragdoll / their clip not playing
    void observe(ULONGLONG now){
        if(!first || !second || !startedAt || now<startedAt)return;
        const Ped who[2]={actor,subject};
        const unsigned roleClip[2]={first,second};
        for(int i=0;i<2;++i){
            Role& r=traced[i];
            const bool plays=active(who[i],roleClip[i]);
            const float v=phaseOf(who[i],roleClip[i]);
            if(plays && r.firstMs<0){r.firstMs=static_cast<long long>(now-startedAt);r.movedAt=now;}
            r.playing=plays;
            if(v>=0.f && v!=r.last){
                r.last=v;r.stalled=false;
                if(plays){r.moved=v;r.movedAt=now;}
            }else if(plays && r.movedAt && now-r.movedAt>200 && !r.stalled){
                r.stalled=true;++r.stalls;r.stallPhase=r.last;
            }
        }
        // R11 18:02:31: the breakout ended with the officer ragdolled and their clip gone, order unknown. Log only.
        if(step==Step::Bridging || step==Step::Escaping){
            if(!officerLostAt && !traced[0].playing)officerLostAt=now;
            if(!officerFellAt && vh::runtime.exists(Escort::ragdoll) && vh::invoke<bool>(Escort::ragdoll,actor))officerFellAt=now;
        }
    }
    // Stored readings only; nothing is read here. Truncates, never overruns.
    void traceText(char* out,size_t size,ULONGLONG now) const {
        const Role& o=traced[0];const Role& s=traced[1];
        auto idle=[&](const Role& r){return r.movedAt && now>=r.movedAt?now-r.movedAt:0ull;};
        _snprintf_s(out,size,_TRUNCATE," / trace key+%llu start%u+%llu ms / officer first %lld moved %.3f idle %llu play %d stalls %u@%.3f / subject first %lld moved %.3f idle %llu play %d stalls %u@%.3f",
                    keyAt && now>=keyAt?now-keyAt:0ull,starts,startedAt && now>=startedAt?now-startedAt:0ull,
                    o.firstMs,o.moved,idle(o),int(o.playing),o.stalls,o.stallPhase,
                    s.firstMs,s.moved,idle(s),int(s.playing),s.stalls,s.stallPhase);
    }
    // Who holds p, by the read foreignGrip() already uses (_GET_PED_GRAPPLER, guide-only): evidence only.
    static const char* grappler(Ped p,Ped me){
        if(!exists(p) || !grappled(p))return "none";
        if(!vh::runtime.exists(0x9DD62CE82F48514Aull))return "unavailable";
        const Ped by=vh::invoke<Ped>(0x9DD62CE82F48514Aull,p);
        return !by.valid()?"missing":by==me?"self":"other";
    }
    // Task-conflict evidence on a live subject: the item and scenario reads ambientBusy() uses, EMS
    // treatment (responders may clear a downed ambient patient's tasks), ownership, our event hold.
    void conflictText(char* out,size_t size) const {
        out[0]=0;
        if(!exists(subject) || IS_ENTITY_DEAD(subject))return;
        const int itemBusy=vh::runtime.exists(CustodyClips::itemInteraction)?int(vh::invoke<bool>(CustodyClips::itemInteraction,subject,FALSE)):-1;
        const int sceneBusy=vh::runtime.exists(Surrender::scenarioActive)?int(vh::invoke<bool>(Surrender::scenarioActive,subject,FALSE)):-1;
        _snprintf_s(out,size,_TRUNCATE," / subject item %d scenario %d ems %d mission %d events held %d",
                    itemBusy,sceneBusy,int(underTreatment(subject)),IS_ENTITY_A_MISSION_ENTITY(subject)?1:0,int(eventsBlocked));
    }

    static float turnOf(const Clip& c){return std::atan2(2.f*c.qw*c.qy,c.qw*c.qw-c.qy*c.qy);}
    static float signedWrap(float r){while(r>3.14159265f)r-=6.2831853f;while(r<-3.14159265f)r+=6.2831853f;return r;}
    // How far the subject must turn for the officer to stand where clip c authors them.
    static float subjectTurn(const Clip& c,const Vector3& officerInSubject){
        float rx=0,ry=0;reverse(c,rx,ry);
        return std::abs(signedWrap(std::atan2(officerInSubject.x,officerInSubject.y)-std::atan2(rx,ry)));
    }
    // The officer's origin in the subject's frame, derived from the ATT row.
    static void reverse(const Clip& c,float& rx,float& ry){
        const float cs=c.qw*c.qw-c.qy*c.qy,sn=2.f*c.qw*c.qy;
        rx=-c.x*cs-c.y*sn;ry=c.x*sn-c.y*cs;
    }
    // Officer position in the subject's frame -> sector, +/-22.5 deg, clockwise.
    static unsigned sectorOf(float right,float ahead){
        float deg=std::atan2(right,ahead)*57.2957795f;
        if(deg<0)deg+=360.f;
        return static_cast<unsigned>((deg+22.5f)/45.f)%8u;
    }
    static bool moving(Ped p){
        return vh::runtime.exists(running) && vh::runtime.exists(sprinting) && exists(p) &&
            (vh::invoke<bool>(running,p) || vh::invoke<bool>(sprinting,p));
    }
    // The same reads as before, split (Test 10: walking pedestrians refused only as "not upright").
    // nullptr when upright, else the first read that failed.
    static const char* uprightWhy(Ped p){
        if(!exists(p))return "gone";
        if(IS_ENTITY_DEAD(p) || IS_PED_DEAD_OR_DYING(p,FALSE))return "dead or dying";
        // R25: 90 refusals in the log were people .5 to 4.8 m away, outside any car, with IS_PED_ON_FOOT false. Test 27
        // saw the same on a walking prisoner. Being outside a vehicle and not down, below, is what counts.
        if(!Escort::outsideVehicle(p))return "in vehicle";
        if(const char* r=Escort::downReason(p))return r;
        if(Escort::occupiedElsewhere(p))return "attached";
        if(grappled(p))return "grappled";
        if(Escort::stateOf(p))return "carry state";
        if(Escort::carrierOf(p).valid())return "carried";
        if(IS_PED_CUFFED(p))return "cuffed";
        return nullptr;
    }
    static bool upright(Ped p){return !uprightWhy(p);}
    // The officer runs; the upright subject may stand, walk or run, within 60 degrees
    // of the officer's facing. nullptr when both qualify, else the reason.
    // minGap: .5 m to pick a target; minEntry while staging a target already chosen.
    static const char* refusal(Ped me,Ped p,float minGap=.5f){
        if(me==p)return "self";
        if(!upright(me))return "officer not upright";
        if(!moving(me))return "officer not running";
        if(const char* why=danger(me,p,minGap))return why;
        const auto ahead=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(me,position(p));
        if(!(ahead.y>0.f && std::abs(std::atan2(ahead.x,ahead.y))<=1.0472f))return "not in front";
        return nullptr;
    }
    // 0.7.0 Test 9 (02:10:42, 02:11:10/:23/:29): four accepted tackles ended 109-375 ms later on
    // "officer not running" / "not in front", the keypress choice re-applied once the clips streamed.
    // Inside the sector's entry range (staging is next) only these safety reads are repeated; a
    // chase from farther out keeps refusal(): the officer must still run at the subject.
    static const char* danger(Ped me,Ped p,float minGap){
        if(!upright(me))return "officer not upright";
        if(!upright(p))return "subject not upright";
        if(detained(p) || detained(me) || grappled(p) || grappled(me))return "native interaction";
        const auto a=position(me),b=position(p);
        const float gap=std::hypot(b.x-a.x,b.y-a.y);
        if(!(gap>=minGap && gap<=maxReach))return "out of reach";
        if(std::abs(a.z-b.z)>.5f)return "elevation";
        return nullptr;
    }
    // Test 9 02:10:59 / 02:11:27: the front subject's clip was gone 109 / 125 ms after play (upright, no
    // ragdoll, no flight) and again after the one restart. The pair cuffs settle their subject first
    // (preparePairedEntry stand-still; interruptAmbientTask clears a running task with Escort::clearNow);
    // the tackle never did. Cleared before placing and before the one restart, the same call, only on a
    // subject we may control: upright, not in a native arrest either way. Nothing is frozen.
    // shortcut: that the subject's own task took the clip is unproven; the trace's "subject first -1"
    // (never played) against a later loss tells which, upgrade from the next field log.
    bool clearTask() const {
        if(!vh::runtime.exists(Escort::clearNow) || !upright(subject) || detained(subject) || grappled(subject) ||
           arrestActive(actor,subject) || arrestingSomeone(subject))return false;
        vh::invoke<void>(Escort::clearNow,subject,FALSE,FALSE);
        return true;
    }
    static bool candidate(Ped me,Ped p){return !refusal(me,p);}
    // An ambient item interaction or scenario (native-custody.inc pair clips, Test 14) that would take
    // the subject's scripted clip back. stop: request its end, as the pair clips do. Never another
    // owner's (mission) actor.
    static bool ambientBusy(Ped p,bool stop){
        if(!exists(p) || IS_ENTITY_A_MISSION_ENTITY(p))return false;
        const bool item=vh::runtime.exists(CustodyClips::itemInteraction) && vh::invoke<bool>(CustodyClips::itemInteraction,p,FALSE);
        const bool scene=vh::runtime.exists(Surrender::scenarioActive) && vh::invoke<bool>(Surrender::scenarioActive,p,FALSE);
        const bool exiting=vh::runtime.exists(Surrender::scenarioExiting) && vh::invoke<bool>(Surrender::scenarioExiting,p,FALSE);
        if(stop && item && vh::runtime.exists(CustodyClips::clearSecondary))vh::invoke<void>(CustodyClips::clearSecondary,p);
        if(stop && scene && !exiting && vh::runtime.exists(Surrender::exitScenario))vh::invoke<void>(Surrender::exitScenario,p);
        return item || scene || exiting;
    }
    // R11: 9 of 10 ambient waits ran the full ambientMs with the scenario still active, no item in any, while the
    // officer ran 2-3 m on through the keypress sector's entries to about .5 m. The wait gained nothing there:
    // stage() clears the subject's task itself (18:03:10 staged with the scenario active, both roles played to a
    // finished cuff). So a scenario alone stops the wait where the sector is about to run out (its shortest
    // entry plus ambientLead, about .1 s of running) and only if that approach passes every check now.
    // An item interaction, a farther or a refused approach waits as before.
    static constexpr float ambientLead=.5f;
    bool lastAmbientEntry(float gap) const {
        if(vh::runtime.exists(CustodyClips::itemInteraction) && vh::invoke<bool>(CustodyClips::itemInteraction,subject,FALSE))return false;
        float shortest=std::hypot(tackles[sector].x,tackles[sector].y)-entryWindow;
        if(directional)for(const auto& e:entries)if(e.sector==sector)shortest=(std::min)(shortest,e.gap);
        if(gap>shortest+ambientLead)return false;
        Fit f{};Clip use=tackles[sector];float from=0.f;int entry=-1;char why[96]{};
        return approach(sector,gap,f,use,from,entry,why,sizeof(why))==1;
    }
    // See Test 7 above. clips: also no ragdoll at all (our clips about to play).
    void steady(bool clips){
        if(!exists(subject) || IS_ENTITY_DEAD(subject))return;
        if(!impactOff && vh::runtime.exists(impactRagdoll)){vh::invoke<void>(impactRagdoll,subject,FALSE);impactOff=true;}
        if(clips && !ragdollOff && vh::runtime.exists(canRagdoll)){vh::invoke<void>(canRagdoll,subject,FALSE);ragdollOff=true;}
        // Test 8/9: subject clips lost at contact with no ragdoll and no flight, the officer's playing on.
        // An ambient ped's event response (shocking event, a running officer) takes its task back; our
        // other scripted holds on ambient peds block that first (patrol.cpp blockAmbientEvents, Native-
        // reference.csv:902, corroborated: traffic stop, incident actors, medical patient). Only a subject
        // we claimed here (retained: an ambient, non-mission ped, so default unblocked) and only while
        // our clips play; release() unblocks it. Another owner's actor is never touched.
        if(clips && retained && !eventsBlocked && vh::runtime.exists(blockAmbientEvents)){
            vh::invoke<void>(blockAmbientEvents,subject,TRUE);eventsBlocked=true;
        }
    }
    // The subject's state for loss lines: IS_PED_RAGDOLL and IS_PED_FLEEING (-1 unavailable), then
    // Escort::downReason ("ragdoll" there is the same read; "getting up", injury etc. are not).
    static void stateOf(Ped p,char* out,size_t size){
        if(!exists(p)){sprintf_s(out,size,"subject gone");return;}
        const int rag=vh::runtime.exists(Escort::ragdoll)?int(vh::invoke<bool>(Escort::ragdoll,p)):-1;
        const int flee=vh::runtime.exists(fleeing)?int(vh::invoke<bool>(fleeing,p)):-1;
        const char* r=uprightWhy(p);
        sprintf_s(out,size,"subject ragdoll %d fleeing %d %s",rag,flee,r?r:"upright");
    }
    // Sector frozen here. False leaves nothing changed.
    bool begin(Ped me,Ped p,ULONGLONG now){
        if(step!=Step::None)return false;
        for(auto id:{CustodyClips::valid,CustodyClips::load,CustodyClips::ready,CustodyClips::drop,CustodyClips::play,
                     CustodyClips::playing,CustodyClips::stop,CustodyClips::setYaw,CustodyClips::bearing,
                     CustodyClips::atPoint,CustodyClips::occupied,running,sprinting})
            if(!vh::runtime.exists(id))return false;
        if(!vh::invoke<bool>(CustodyClips::valid,runDict) || !vh::invoke<bool>(CustodyClips::valid,proneDict))return false;
        const auto local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(p,position(me));
        sector=sectorOf(local.x,local.y);
        vh::invoke<void>(CustodyClips::load,runDict);vh::invoke<void>(CustodyClips::load,proneDict);
        loaded=true;actor=me;subject=p;step=Step::Loading;startBy=now+streamMs;chaseBy=now+chaseMs;checkAt=now;keyAt=now;
        steady(false);
        if(ambientBusy(p,true)){
            ambientBy=now+ambientMs;
            fleetSample("Tackle / subject ambient task stop requested before staging");
        }
        const auto& c=tackles[sector];
        char line[176];
        sprintf_s(line,"Tackle / requested / sector %u %s / officer at %.1f deg / gap %.2f / authored span %.2f / subject running %d",
                  sector,c.name,std::atan2(local.x,local.y)*57.2957795f,std::hypot(local.x,local.y),std::hypot(c.x,c.y),int(moving(p)));
        fleetSample(line);
        return true;
    }
    // A shared layout fitted along the live officer-subject line: each role
    // moves half the span error, and turns to the authored headings.
    struct Fit { Vector3 a,b; float headingA,headingB,move,turnA,turnB,fx,fy; }; // fx,fy: officer forward
    // R11: every occupied query below ignores the officer, also on the subject's own path, so the subject can be
    // what answers. The first positive sample before the clips and the first one after them are each identified
    // once through obstructionProbe: evidence only, still refused in this tick; guard() reads and logs the answer,
    // also after the attempt ended. True: a listed vehicle's box is within range.
    mutable unsigned identified=0; // once per attempt: 1 entry, 2 clips, 4 handoff, 8 floorNote(), 16 slide pass
    bool identify(const char* where,const Vector3& at,float range) const {
        const unsigned phaseBit=handoff?4u:step==Step::Loading || step==Step::Placing?1u:2u;
        if(identified&phaseBit)return false;
        identified|=phaseBit;
        obstructionProbe.launch("Tackle",where,at,range,actor,subject,actor);
        return obstructionProbe.vehicle();
    }
    // R12, the settled prone handoff only (handoff: both clips done, nobody running). R11 18:05:14: a mirrored
    // pair with the authored relative heading was refused on the officer's own spot with the subject .60 m away,
    // and their new marks lie on each other's old ones, so the subject answers on most of the slide. A sample
    // passes only when its own completed probe says the subject alone is there. Bounded: one probe per sample
    // (at most 3 per role: mirrorMove at .6 m steps), 6 reads each; a full table refuses.
    bool handoff=false;
    mutable bool probeWait=false; // this tick's slide check still waits for an answer
    mutable std::array<ObstructionProbe,6> slideProbes{};
    static constexpr float slideRange=.45f,officerReach=slideRange+.35f; // sampled sphere, plus the officer's body
    bool onlySubjectThere(const Vector3& v) const {
        ObstructionProbe* probe=nullptr;
        for(auto& o:slideProbes)if(o.since && distance(o.at,v)<=ObstructionProbe::settled){probe=&o;break;}
        if(!probe){
            for(auto& o:slideProbes)if(!o.since){probe=&o;break;}
            if(!probe)return false;
            probe->launch("Tackle",distance(v,position(actor))<=.01f?"officer's own start":
                                   distance(v,position(subject))<=.01f?"subject's own start":"handoff slide",
                          v,slideRange,actor,subject,actor);
        }
        if(probe->vehicle())return false; // a measured car needs no answer: refused in this tick
        if(probe->pending()){probeWait=true;return false;}
        // Either role moved since: the answer is about another layout.
        if(!probe->onlyPartner() || distance(position(actor),probe->officerAt)>ObstructionProbe::settled ||
           distance(position(subject),probe->subjectAt)>ObstructionProbe::settled)return false;
        // Still hit with the subject ignored: only the officer standing there explains that.
        if(!probe->otherClears && distance(probe->officerAt,v)>officerReach)return false;
        if(!(ObstructionProbe::nearestCar(actor,v)>slideRange))return false; // read now; unreadable is -1
        if(!(identified&16u)){
            identified|=16u;
            fleetSample("Tackle / handoff slide hit only the subject / rest of the path checked");
        }
        return true;
    }
    // R19: at entry the occupied query answers on the officer's own feet with nothing there. Of the R12 shift's
    // completed entry probes, every one with the nearest car's box beyond the sampled .45 m found no vehicle and
    // no third person (.69 to 2.54 m), and every one that found something had a box within .33 m. 42 of 60 failed
    // tackles ended this way. So a positive sample counts only with a measured car within its reach, or when the
    // cars could not be read. Walls and bystanders have their own checks on the same path, unchanged. The settled
    // prone handoff keeps its stricter proof.
    bool nothingThere(const Vector3& v,float range) const {
        if(handoff || step!=Step::Loading)return false;
        const float car=ObstructionProbe::nearestCar(actor,v);
        if(!(car>range+.05f))return false; // -1: unreadable
        if(!(identified&32u)){
            identified|=32u;
            char line[128];sprintf_s(line,"Tackle / entry sample answered with no car within %.2f m / nearest %.2f m / walls and people checked",range,car);
            fleetSample(line);
        }
        return true;
    }
    // Wall, parked vehicle or third person on the straight move p -> q; landing: no car within 1 m of q.
    bool blocked(const Vector3& p,const Vector3& q,bool landing,char* why,size_t size,bool* person=nullptr) const {
        const float len=std::hypot(q.x-p.x,q.y-p.y);
        if(len>.05f && custodyWall(p,q)){sprintf_s(why,size,"wall on path");return true;}
        const int steps=(std::max)(1,static_cast<int>(std::ceil(len/.6f)));
        for(int i=0;i<=steps;++i){
            const float t=static_cast<float>(i)/static_cast<float>(steps);
            const Vector3 v{p.x+t*(q.x-p.x),p.y+t*(q.y-p.y),p.z+t*(q.z-p.z),0};
            if(vh::invoke<bool>(CustodyClips::occupied,v,.45f,FALSE,TRUE,FALSE,FALSE,FALSE,actor,FALSE)){
                // Test 10: three refusals at 0.0 m, on the start mark itself. Still refused; the log says
                // whether a car is within .25 m of the mark (on it) or only beside it, to tell false positives.
                if(nothingThere(v,slideRange))continue;
                const int tight=i?-1:int(vh::invoke<bool>(CustodyClips::occupied,v,.25f,FALSE,TRUE,FALSE,FALSE,FALSE,actor,FALSE));
                // Settled handoff only, and only this sample. Every other sample and check below still applies.
                // Waiting: look at the rest now, so every answer is requested at once and a real refusal is seen.
                if(handoff && (onlySubjectThere(v) || probeWait))continue;
                const bool car=identify(i?"path":"start mark",v,.45f);
                sprintf_s(why,size,"%s on path at %.1f m / within .25 m %d",car?"vehicle":"obstruction",t*len,tight);return true;
            }
        }
        if(landing && vh::invoke<bool>(CustodyClips::occupied,q,1.f,FALSE,TRUE,FALSE,FALSE,FALSE,actor,FALSE) && !nothingThere(q,1.f)){
            const bool car=identify("landing",q,1.f);
            sprintf_s(why,size,"%s at landing",car?"vehicle":"obstruction");return true;
        }
        std::vector<Ped> roster;
        if(!nearbyRoster(actor,roster)){sprintf_s(why,size,"bystanders unknown");return true;}
        for(auto o:roster)if(o!=actor && o!=subject && exists(o)){
            const auto r=position(o);
            const float along=(r.x-p.x)*(q.x-p.x)+(r.y-p.y)*(q.y-p.y);
            const float t=len>.001f?(std::max)(0.f,(std::min)(1.f,along/(len*len))):0.f;
            if(std::hypot(r.x-(p.x+t*(q.x-p.x)),r.y-(p.y+t*(q.y-p.y)))<.6f && std::abs(r.z-p.z)<1.8f){
                // Prone handoff only (person given): someone strictly behind a real slide that ends clear of
                // them is only being left. The other role's own check covers its path and mark.
                if(person && len>.001f && along<0.f && std::hypot(r.x-q.x,r.y-q.y)>=.6f)continue;
                if(person)*person=true;
                sprintf_s(why,size,"bystander on path");return true;
            }
        }
        if(probeWait){sprintf_s(why,size,"obstruction identity pending");return true;}
        return false;
    }
    // R11 18:05:03/:06: "no floor" hid which of custodyFloor()'s limits refused. Log only, after a refusal, once
    // per attempt: its two sources (RecoveryUnit::ground) read again. The ray is read in its launching tick there
    // too, so "pending" means the floor was never answered, not that there is none.
    void floorNote(const char* which,const Vector3& at) const {
        if(identified&8u)return;
        identified|=8u;
        constexpr uint64_t cast=0x5CE1AA79C886F927ull;
        char ground[64]="unavailable",ray[64]="unavailable";
        auto above=at,below=at;
        above.z+=2.5f;below.z-=2.3f;
        if(vh::runtime.exists(CustodyClips::groundZ)){
            alignas(16) float height[8]{},normal[8]{};
            if(vh::invoke<bool>(CustodyClips::groundZ,above,height,normal))
                _snprintf_s(ground,sizeof(ground),_TRUNCATE,"%+.2f m normal %.2f",height[0]-at.z,normal[2]);
            else sprintf_s(ground,"miss");
        }
        if(vh::runtime.exists(cast) && vh::runtime.exists(casualty_query::result)){
            const auto handle=vh::invoke<int>(cast,above,below,1,Entity{},7);
            alignas(16) uint64_t hit=0;
            alignas(16) Entity entity{};
            alignas(16) Vector3 spot{},surface{};
            const unsigned got=handle?vh::invoke<unsigned>(casualty_query::result,handle,&hit,&spot,&surface,&entity,FALSE):0u;
            if(got==2 && hit)_snprintf_s(ray,sizeof(ray),_TRUNCATE,"%+.2f m normal %.2f",spot.z-at.z,surface.z);
            else sprintf_s(ray,"%s",got==2?"miss":got==1?"pending":handle?"invalid":"not launched");
        }
        char line[256];
        _snprintf_s(line,sizeof(line),_TRUNCATE,"Tackle / no floor / %s mark / ground %s / ray %s / limits normal above .82, height within 1.50 m",
                    which,ground,ray);
        fleetSample(line);
    }
    // Same grade: mark's floor within .16 m of the floor under from; mark.z follows it.
    bool grade(const Vector3& from,Vector3& mark,char* why,size_t size) const {
        float floorFrom=0,floorTo=0;
        const bool standing=custodyFloor(from,floorFrom);
        if(!standing || !custodyFloor(mark,floorTo)){
            floorNote(standing?"new":"current",standing?mark:from);
            sprintf_s(why,size,"no floor");return false;
        }
        if(std::abs(floorFrom-floorTo)>.16f){sprintf_s(why,size,"slope %.2f m",std::abs(floorFrom-floorTo));return false;}
        mark.z=from.z+floorTo-floorFrom;
        return true;
    }
    bool fit(const Clip& c,float window,bool checkPath,Fit& out,char* why,size_t size,float turnLimit=maxTurn,float officerTurn=maxTurn) const {
        const auto a=position(actor),b=position(subject);
        const float gap=std::hypot(b.x-a.x,b.y-a.y),span=std::hypot(c.x,c.y);
        if(gap<.05f || std::abs(gap-span)>window){sprintf_s(why,size,"entry distance %.2f m for %.2f m",gap,span);return false;}
        if(std::abs(a.z-b.z)>.5f){sprintf_s(why,size,"elevation %.2f m",std::abs(a.z-b.z));return false;}
        const auto lo=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(actor,b);
        const auto ls=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(subject,a);
        out.turnA=std::abs(signedWrap(std::atan2(lo.x,lo.y)-std::atan2(c.x,c.y)));
        out.turnB=subjectTurn(c,ls);
        if(out.turnA>officerTurn || out.turnB>turnLimit){
            sprintf_s(why,size,"turn officer %.0f subject %.0f deg",out.turnA*57.2957795f,out.turnB*57.2957795f);return false;
        }
        const float ux=(b.x-a.x)/gap,uy=(b.y-a.y)/gap,half=(gap-span)*.5f;
        out.a=a;out.b=b;out.move=std::abs(half);
        out.a.x+=ux*half;out.a.y+=uy*half;out.b.x-=ux*half;out.b.y-=uy*half;
        if(!grade(a,out.a,why,size) || !grade(b,out.b,why,size))return false;
        // The tackle crosses the whole span: no wall, car or third person on it.
        if(checkPath && custodyWall(a,b)){sprintf_s(why,size,"wall on path");return false;}
        if(checkPath && blocked(out.a,out.b,true,why,size))return false;
        if(checkPath){
            // Rays only (custodyWall), between the marks: no assumed root-motion path.
            const float nx=-uy*bodyHalf,ny=ux*bodyHalf;
            for(float side:{0.f,-1.f,1.f}){
                const Vector3 p{out.a.x+side*nx,out.a.y+side*ny,out.a.z+bodyRise,0},q{out.b.x+side*nx,out.b.y+side*ny,out.a.z+bodyRise,0};
                if(custodyWall(p,q)){sprintf_s(why,size,"obstacle at body height %s",side<0?"left":side>0?"right":"centre");return false;}
            }
        }
        const float across=c.x/span,along=c.y/span;
        const float fx=along*ux-across*uy,fy=across*ux+along*uy;
        out.fx=fx;out.fy=fy;
        const float cs=c.qw*c.qw-c.qy*c.qy,sn=2.f*c.qw*c.qy;
        out.headingA=vh::invoke<float>(CustodyClips::bearing,fx,fy);
        out.headingB=vh::invoke<float>(CustodyClips::bearing,fx*cs-fy*sn,fx*sn+fy*cs);
        if(!std::isfinite(out.headingA) || !std::isfinite(out.headingB)){sprintf_s(why,size,"heading unavailable");return false;}
        return true;
    }
    // Sector k at this gap. 1: fitted, either its full start (gap within entryWindow of the frame-0
    // span) or, inside that span, its nearest measured entry within dirWindow that fits (same turn,
    // path, landing and grade checks as a full start). 0: nothing of k at this gap. -1: refused (why).
    int approach(unsigned k,float gap,Fit& out,Clip& use,float& from,int& entry,char* why,size_t size) const {
        const auto& c=tackles[k];
        const float span=std::hypot(c.x,c.y);
        if(std::abs(gap-span)<=entryWindow){
            use=c;from=0.f;entry=-1;
            return fit(c,entryWindow,true,out,why,size,maxTurn,officerLimit(gap))?1:-1;
        }
        if(gap>span || !directional)return 0;
        int order[std::size(entries)]{};
        int n=0;
        for(int i=0;i<static_cast<int>(std::size(entries));++i)
            if(entries[i].sector==k && std::abs(entries[i].gap-gap)<=dirWindow)order[n++]=i;
        std::sort(order,order+n,[&](int l,int r){return std::abs(entries[l].gap-gap)<std::abs(entries[r].gap-gap);});
        // Test 9 02:11:29: 1.00 m at the keypress (left_45 frame 20, 1.37 m, in window), 0.81 m once the
        // clips streamed: 0.56 m off, so only rear full starts were tried. Below a sector's shortest
        // measured row, that row is still its directed entry, within closeWindow (at most .75 m per role,
        // the close-staging limit) and the same turn, path, landing and grade checks.
        float window=dirWindow;
        if(!n){
            int last=-1;
            for(int i=0;i<static_cast<int>(std::size(entries));++i)
                if(entries[i].sector==k && (last<0 || entries[i].gap<entries[last].gap))last=i;
            if(last<0 || gap>=entries[last].gap)return 0;
            order[n++]=last;window=closeWindow;
        }
        for(int i=0;i<n;++i){
            const auto& e=entries[order[i]];
            const Clip mid=entryClip(e);
            if(fit(mid,window,true,out,why,size,maxTurn,officerLimit(gap))){
                use=mid;from=static_cast<float>(e.frame)/static_cast<float>(e.last);entry=order[i];
                return 1;
            }
        }
        return -1;
    }
    Fit staged{}; // The tackle's fitted marks, for the one start resync.
    void place(const Fit& f) const {
        if(vh::runtime.exists(CustodyClips::apart))vh::invoke<void>(CustodyClips::apart,actor,subject,TRUE);
        if(f.move>.001f){
            vh::invoke<void>(CustodyClips::atPoint,actor,f.a,TRUE,TRUE,FALSE,0.f);
            vh::invoke<void>(CustodyClips::atPoint,subject,f.b,TRUE,TRUE,FALSE,0.f);
        }
        vh::invoke<void>(CustodyClips::setYaw,actor,f.headingA);
        vh::invoke<void>(CustodyClips::setYaw,subject,f.headingB);
    }
    // See placeTolerance. nullptr: clip c's layout read back within placeTolerance; play now.
    const char* stage(const Fit& f,const Clip& c){
        Fit g=f;
        subjectCleared=clearTask();
        place(g);
        g.move=1.f; // a correction writes both positions
        unsigned placements=1,frames=0;
        float miss=0.f,speed=0.f,lead=0.f,subjectSpeed=0.f;
        Vector3 lo{},ls{};
        const char* verdict=nullptr;
        char why[96]{};
        const ULONGLONG began=tickNow();
        ULONGLONG last=began;
        for(;;){
            guard(actor);vh::runtime.wait(0);++frames;
            const ULONGLONG at=tickNow(),frameMs=at-last;last=at;
            // The script yielded: the player may have switched characters, either actor may be gone.
            if(PLAYER_PED_ID()!=actor){verdict="officer changed during staging";break;}
            if(!exists(actor) || !exists(subject) || IS_ENTITY_DEAD(actor) || IS_ENTITY_DEAD(subject)){verdict="actor lost during staging";break;}
            lo=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(actor,position(subject));
            ls=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(subject,position(actor));
            miss=(std::max)(std::hypot(lo.x-c.x,lo.y-c.y),std::hypot(ls.x-c.vicX,ls.y-c.vicY));
            speed=vh::runtime.exists(0x5ACC207E04945AEFull)?GET_ENTITY_SPEED(actor):0.f;
            // The pair cuffs gate on both roles' speed; a fleeing subject's residual run counts too.
            subjectSpeed=vh::runtime.exists(0x5ACC207E04945AEFull)?GET_ENTITY_SPEED(subject):0.f;
            // Aligned but still sprinting: the clip starts a frame later, so the last frame's travel
            // at this speed counts against the tolerance too.
            lead=(std::max)(speed,subjectSpeed)*static_cast<float>(frameMs)*.001f;
            if(miss+lead<=placeTolerance)break;
            if(frames>=stageFrames){
                verdict=miss>placeTolerance?"staged layout not held":speed>=subjectSpeed?"officer still moving at staging":"subject still moving at staging";break;
            }
            if(speed>settleSpeed || subjectSpeed>settleSpeed)continue; // residual run: let it settle
            if(placements>=placeTries){verdict="staged layout not held";break;}
            const auto a=position(actor),b=position(subject);
            if(std::hypot(a.x-f.a.x,a.y-f.a.y)>placeReach || std::hypot(b.x-f.b.x,b.y-f.b.y)>placeReach){
                verdict="staging displaced beyond correction";break;
            }
            if(blocked(a,f.a,false,why,sizeof(why)) || blocked(b,f.b,false,why,sizeof(why))){verdict="staging correction blocked";break;}
            place(g);++placements;
        }
        stagedMiss=miss;stagedPlacements=placements;stagedFrames=frames;stagedMs=tickNow()-began;
        if(verdict || placements>1 || frames>1){
            char line[448];
            _snprintf_s(line,sizeof(line),_TRUNCATE,"Tackle / staging %s / %s / placements %u frames %u / %llu ms / officer frame %.2f %.2f expected %.2f %.2f / subject frame %.2f %.2f expected %.2f %.2f / miss %.2f m / officer speed %.2f subject %.2f lead %.2f m / task cleared %d%s%s",
                      verdict?"refused":placements>1?"corrected":"settled",c.name,placements,frames,stagedMs,lo.x,lo.y,c.x,c.y,ls.x,ls.y,c.vicX,c.vicY,miss,speed,subjectSpeed,lead,
                      int(subjectCleared),verdict?" / ":"",verdict?(why[0]?why:verdict):"");
            fleetSample(line);
        }
        return verdict;
    }
    // The one start correction (see resyncAlong). nullptr: both restarted on the staged marks.
    const char* resync(const Clip& t,float pa,float pb,ULONGLONG now){
        const bool officerLeads=pa>pb;
        const Ped lead=officerLeads?actor:subject;
        const Vector3 mark=officerLeads?staged.a:staged.b,other=officerLeads?staged.b:staged.a;
        const float cs=t.qw*t.qw-t.qy*t.qy,sn=2.f*t.qw*t.qy;
        const float fx=officerLeads?staged.fx:staged.fx*cs-staged.fy*sn,fy=officerLeads?staged.fy:staged.fx*sn+staged.fy*cs;
        const auto p=position(lead),q=position(officerLeads?subject:actor);
        const float dx=p.x-mark.x,dy=p.y-mark.y,along=dx*fx+dy*fy,lateral=dx*fy-dy*fx;
        const float stray=std::hypot(q.x-other.x,q.y-other.y);
        // The other role seen from the leader: authored, less the leader's own forward run.
        const auto view=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(lead,q);
        const float ex=officerLeads?t.x:t.vicX,ey=(officerLeads?t.y:t.vicY)-along,error=std::hypot(view.x-ex,view.y-ey);
        const bool onPath=(std::min)(pa,pb)<=resyncLag && along>=-.15f && along<=resyncAlong && std::abs(lateral)<=resyncSide &&
            std::abs(p.z-mark.z)<=.3f && stray<=resyncSide && error<=resyncSide;
        char why[96]{};
        const bool clear=onPath && !blocked(p,mark,false,why,sizeof(why)) && !blocked(staged.a,staged.b,true,why,sizeof(why));
        char line[288];
        sprintf_s(line,"Tackle / start skew / %s / officer %.3f subject %.3f / %s restarted %d / drift %.2f m / along %.2f lateral %.2f / other moved %.2f / other in leader frame %.2f %.2f expected %.2f %.2f%s%s",
                  t.name,pa,pb,officerLeads?"officer":"subject",int(clear),std::hypot(dx,dy),along,lateral,stray,
                  view.x,view.y,ex,officerLeads?t.y:t.vicY,why[0]?" / ":"",why);
        fleetSample(line);
        if(!onPath)return "tackle roles out of phase";
        if(!clear)return "tackle restart blocked";
        Fit g=staged;g.move=1.f; // Both back on their verified marks, even if one barely moved.
        // Same tick, no stage(): a clip still playing would move its role during a read-back frame.
        place(g);start(runDict,t,.125f,now,entryFrom);
        return nullptr;
    }
    // Test 6: the subject's clip gone at the first check while the officer's plays. One synchronized
    // restart of both on the staged marks if the subject is upright and still on its mark, the
    // officer within resyncAlong of its own, and both paths clear. nullptr: restarted.
    const char* restartDropped(const Clip& t,float pa,ULONGLONG now){
        const auto p=position(actor),q=position(subject);
        const float drift=std::hypot(p.x-staged.a.x,p.y-staged.a.y),stray=std::hypot(q.x-staged.b.x,q.y-staged.b.y);
        const bool onMarks=drift<=resyncAlong && stray<=resyncSide && std::abs(p.z-staged.a.z)<=.3f && upright(subject);
        char why[96]{};
        const bool clear=onMarks && !blocked(p,staged.a,false,why,sizeof(why)) && !blocked(staged.a,staged.b,true,why,sizeof(why));
        char state[96],line[400];
        stateOf(subject,state,sizeof(state));
        // Test 9: first -1 = the subject never read playing since this start (not a drop).
        _snprintf_s(line,sizeof(line),_TRUNCATE,"Tackle / subject clip dropped / %s / officer %.3f / %llu ms after start / officer drift %.2f m / subject moved %.2f m / %s / restarted %d%s%s / start %u / subject first %lld ms, last moved %.3f / officer first %lld ms",
                  t.name,pa,now>startedAt?now-startedAt:0ull,drift,stray,state,int(clear),why[0]?" / ":"",why,
                  starts,traced[1].firstMs,traced[1].moved,traced[0].firstMs);
        fleetSample(line);
        if(!onMarks)return continueSubject(t,pa,now)?nullptr:"tackle interrupted";
        if(!clear)return "tackle restart blocked";
        // Whatever took the subject's clip (never played: subject first -1; or lost) is cleared first.
        subjectCleared=clearTask();
        Fit g=staged;g.move=1.f;
        place(g);start(runDict,t,.125f,now,entryFrom); // same tick, see resync()
        char note[64];
        sprintf_s(note,"Tackle / restart / subject task cleared %d",int(subjectCleared));
        fleetSample(note);
        return nullptr;
    }
    // Test 10 13:15:53 (left_45): the subject's clip dropped 297 ms in with both roles already moved
    // (officer .59 m, subject .42 m), so the mark restart was refused. Nobody is moved here: only when
    // both live frames match the measured layout at the officer's phase (as stage() reads back), the
    // subject's clip is replayed from that phase; the officer plays on. Phases are verified at the next
    // confirmation. Elsewhere (no measured rows at that phase, off layout, down) it ends as before.
    bool continueSubject(const Clip& t,float pa,ULONGLONG now){
        float ex=0,ey=0,vx=0,vy=0,miss=-1.f;
        const auto lo=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(actor,position(subject));
        const auto ls=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(subject,position(actor));
        const char* no=nullptr;
        if(pa<0.f)no="officer phase unreadable";
        else if(const char* fault=uprightWhy(subject))no=fault;
        else if(!authoredAt(t,pa,ex,ey,&vx,&vy))no="no measured layout at this phase";
        else{
            miss=(std::max)(std::hypot(lo.x-ex,lo.y-ey),std::hypot(ls.x-vx,ls.y-vy));
            if(miss>placeTolerance)no="off the measured layout";
        }
        if(!no){
            subjectCleared=clearTask();
            play(subject,second,t,.125f,pa,1.f);
            checkAt=now+350;seen=false;rejoinPending=true;
        }
        char line[288];
        _snprintf_s(line,sizeof(line),_TRUNCATE,"Tackle / subject continuation %s / %s from %.4f / subject in officer frame %.2f %.2f measured %.2f %.2f / officer in subject frame %.2f %.2f measured %.2f %.2f / miss %.2f m%s%s",
                    no?"refused":"in place",t.name,pa,lo.x,lo.y,ex,ey,ls.x,ls.y,vx,vy,miss,no?" / ":" / task cleared ",no?no:(subjectCleared?"1":"0"));
        fleetSample(line);
        return !no;
    }
    // Officer V4 clip lost with the subject's still playing (Test 6 twice, Test 10 13:16:08 at 422 ms,
    // each just after the 0.4 s bridge). Once: the officer's role is replayed from the subject's phase
    // (V4's start phase is honoured, Test 6), only with both roots together and the officer not
    // ragdolled; nobody is moved, verified at the next confirmation. No roll, no cuffs either way.
    const char* reacquireOfficer(ULONGLONG now){
        reacquired=true;
        const float pb=phaseOf(subject,second);
        const float roots=distance(position(actor),position(subject));
        const char* no=pb<0.f?"subject phase unreadable":pb>=settledPhase?"subject nearly finished":
            roots>1.5f?"roots apart":Escort::falling(actor)?"officer ragdoll":nullptr;
        if(!no){
            play(actor,first,escape,.0625f,pb,1.f);
            finish=now+static_cast<ULONGLONG>(static_cast<float>(escape.ms)*(1.f-pb));
            checkAt=now+350;seen=false;rejoinPending=true;
        }
        char line[176];
        sprintf_s(line,"Tackle / breakout officer clip lost / %llu ms before finish / subject %.4f / roots %.2f m / %s%s",
                  finish>now?finish-now:0ull,pb,roots,no?"not reacquired / ":"reacquired from subject phase",no?no:"");
        fleetSample(line);
        return no;
    }
    // Why the prone subject may not be resumed, or nullptr. Not uprightWhy()/downReason(): both refuse lying
    // down, which is the cuff's own pose. advance() has already checked identity, death, arrest, grip, vehicle.
    const char* proneConflict() const {
        if(Escort::falling(subject))return "ragdoll";
        if(Escort::rising(subject))return "getting up";
        if(const char* hurt=Escort::injuryReason(subject))return hurt;
        if(Escort::busy(subject))return "held or carried";
        if(IS_PED_CUFFED(subject))return "already cuffed";
        if(arrestActive(actor,subject) || arrestingSomeone(subject))return "native arrest";
        if(underTreatment(subject))return "under treatment";
        if(vh::runtime.exists(fleeing) && vh::invoke<bool>(fleeing,subject))return "fleeing";
        // Read directly: ambientBusy() skips mission entities, and the subject is one while we hold it.
        if((vh::runtime.exists(CustodyClips::itemInteraction) && vh::invoke<bool>(CustodyClips::itemInteraction,subject,FALSE)) ||
           (vh::runtime.exists(Surrender::scenarioActive) && vh::invoke<bool>(Surrender::scenarioActive,subject,FALSE)))return "ambient task";
        return nullptr;
    }
    // The subject's prone clip lost after the officer's release (only a non-resisting cuff releases). Once:
    // that clip alone is replayed where they lie. The officer stays free, nobody is placed, no task is
    // cleared, no roll. Unconfirmed at checkAt, rewound or lost again: no cuffs.
    bool resumeSubject(ULONGLONG now){
        const auto& c=cuffs[cuff];
        const auto at=position(subject);
        const float drift=std::hypot(at.x-provenSpot.x,at.y-provenSpot.y);
        const float tail=1.f-cuffShare(cuffTrimMs+cuffSkipMs,c);
        const char* no=resumeFrom>=0.f?"already resumed once":rewound?"phase went back":
            proven<tail || proven<=freedPhase+stallBand?"no progress near the end":
            now-traced[1].movedAt>resumeFresh?"last phase stale":
            drift>resumeDrift || std::abs(at.z-provenSpot.z)>resumeDrift?"subject moved":
            !closeTo(actor,subject,resumeReach)?"officer too far":proneConflict();
        if(!no){
            resumeFrom=proven;
            play(subject,second,c,.125f,proven,1.f);
            const auto left=static_cast<ULONGLONG>(static_cast<float>(c.ms)*(1.f-proven));
            finish=now+(left>cuffSkipMs?left-cuffSkipMs:0);
            checkAt=now+350;rejoinPending=true;
        }
        char line[176];
        sprintf_s(line,"Tackle / prone cuff subject %s%s / last phase %.4f / moved %.2f m / %llu ms left",
                  no?"not resumed / ":"resumed once",no?no:"",proven,drift,finish-now);
        fleetSample(line);
        return !no;
    }
    // After a single-role replay: both read playing within skewMax, else the pair is not together.
    const char* rejoinCheck(){
        if(!rejoinPending || !seen)return nullptr;
        rejoinPending=false;
        const float pa=phaseOf(actor,first),pb=phaseOf(subject,second);
        const bool together=pa>=0.f && pb>=0.f && std::abs(pa-pb)<=skewMax;
        char line[120];
        sprintf_s(line,"Tackle / rejoined pair %s / officer %.4f subject %.4f",together?"in step":"out of step",pa,pb);
        fleetSample(line);
        return together?nullptr:"rejoined roles out of phase";
    }
    // A coherent mirrored end of a completed tackle (both turns past 90 deg): keep both facings
    // within mirrorTurn / 2 and slide both about their midpoint into clip c's layout.
    bool mirror(const Clip& c,Fit& out,char* why,size_t size) const {
        const auto a=position(actor),b=position(subject);
        const float wx=b.x-a.x,wy=b.y-a.y;
        const auto lo=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(actor,b),ls=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(subject,a);
        const float d0=lo.x*lo.x+lo.y*lo.y,d1=ls.x*ls.x+ls.y*ls.y;
        if(d0<.01f || d1<.01f || std::abs(a.z-b.z)>.5f){sprintf_s(why,size,"roots overlap or elevation");return false;}
        // Each role's world forward, from where it sees the other (x right = (fy,-fx), y forward).
        float ox=(lo.y*wx-lo.x*wy)/d0,oy=(lo.x*wx+lo.y*wy)/d0,sx=(ls.x*wy-ls.y*wx)/d1,sy=(-ls.x*wx-ls.y*wy)/d1;
        const float no=std::hypot(ox,oy),ns=std::hypot(sx,sy);
        if(no<.5f || ns<.5f){sprintf_s(why,size,"frames inconsistent");return false;}
        ox/=no;oy/=no;sx/=ns;sy/=ns;
        const float err=signedWrap(turnOf(c)-std::atan2(ox*sy-oy*sx,ox*sx+oy*sy));
        if(std::abs(err)>mirrorTurn){sprintf_s(why,size,"relative heading off %.0f deg",err*57.2957795f);return false;}
        // Officer turns -err/2, subject +err/2: the authored relative heading, each close to its own.
        const float h=-.5f*err,fx=ox*std::cos(h)-oy*std::sin(h),fy=ox*std::sin(h)+oy*std::cos(h);
        const float dx=c.x*fy+c.y*fx,dy=-c.x*fx+c.y*fy,mx=(a.x+b.x)*.5f,my=(a.y+b.y)*.5f;
        out.a=a;out.b=b;out.a.x=mx-dx*.5f;out.a.y=my-dy*.5f;out.b.x=mx+dx*.5f;out.b.y=my+dy*.5f;
        out.move=(std::max)(std::hypot(out.a.x-a.x,out.a.y-a.y),std::hypot(out.b.x-b.x,out.b.y-b.y));
        out.turnA=out.turnB=std::abs(h);out.fx=fx;out.fy=fy;
        if(out.move>mirrorMove){sprintf_s(why,size,"slide %.2f m",out.move);return false;}
        if(!grade(a,out.a,why,size) || !grade(b,out.b,why,size))return false;
        // Never through anything: each slide, and the space between the new marks.
        if(blocked(a,out.a,false,why,size) || blocked(b,out.b,false,why,size))return false;
        if(custodyWall(out.a,out.b)){sprintf_s(why,size,"wall between marks");return false;}
        const float cs=c.qw*c.qw-c.qy*c.qy,sn=2.f*c.qw*c.qy;
        out.headingA=vh::invoke<float>(CustodyClips::bearing,fx,fy);
        out.headingB=vh::invoke<float>(CustodyClips::bearing,fx*cs-fy*sn,fx*sn+fy*cs);
        if(!std::isfinite(out.headingA) || !std::isfinite(out.headingB)){sprintf_s(why,size,"heading unavailable");return false;}
        return true;
    }
    // Both roles on one tick, one dictionary. from: payload +8 (field10) start
    // phase candidate; hold: payload +0xc (field14), 0 = hold candidate. Defaults
    // are the plain start. finish is the remaining authored time from that phase.
    void start(unsigned key,const Clip& c,float fadeIn,ULONGLONG now,float from=0.f,float hold=1.f){
        dict=key;first=c.att;second=c.vic;
        play(actor,c.att,c,fadeIn,from,hold);
        play(subject,c.vic,c,fadeIn,from,hold);
        finish=now+static_cast<ULONGLONG>(static_cast<float>(c.ms)*(1.f-from));
        checkAt=now+350;seen=false;startedAt=now;
        for(auto& r:traced){r.firstMs=-1;r.playing=r.stalled=false;r.movedAt=0;} // moved survives a restart
        ++starts;
    }
    void play(Ped who,unsigned clip,const Clip& c,float fadeIn,float from=0.f,float hold=1.f) const {
        CustodyClips::Params arg;
        arg.dict=dict;arg.clip=clip;arg.duration=c.ms;arg.fadeIn=fadeIn;
        std::memcpy(&arg.field10,&from,sizeof(from));
        arg.field14=hold;
        vh::invoke<void>(CustodyClips::play,who,&arg);
    }
    bool active(Ped p,unsigned clip) const {
        return exists(p) && !IS_ENTITY_DEAD(p) && vh::invoke<bool>(CustodyClips::playing,p,dict,clip,1);
    }
    float phaseOf(Ped p,unsigned clip) const {
        if(!vh::runtime.exists(phase))return -1.f;
        const float v=vh::invoke<float>(phase,p,dict,clip);
        return v>=0.f && v<=1.f?v:-1.f;
    }
    // The authored subject position in the officer's frame at clip phase p, only where measured rows
    // (entries[], trail[]) bracket that frame for this clip; false elsewhere (no table: back clips, prone).
    // vx,vy (optional): the officer in the subject's frame at the same phase, interpolated the same way.
    static bool authoredAt(const Clip& c,float p,float& x,float& y,float* vx=nullptr,float* vy=nullptr){
        const Entry* lo=nullptr;const Entry* hi=nullptr;
        auto bracket=[&](const Entry& e){
            if(tackles[e.sector].att!=c.att)return;
            const float f=p*static_cast<float>(e.last);
            if(static_cast<float>(e.frame)<=f && (!lo || e.frame>lo->frame))lo=&e;
            if(static_cast<float>(e.frame)>=f && (!hi || e.frame<hi->frame))hi=&e;
        };
        for(const auto& e:entries)bracket(e);
        for(const auto& e:trail)bracket(e);
        if(!lo || !hi)return false;
        const float span=static_cast<float>(hi->frame-lo->frame),w=span>0.f?(p*static_cast<float>(lo->last)-static_cast<float>(lo->frame))/span:0.f;
        x=lo->x+w*(hi->x-lo->x);y=lo->y+w*(hi->y-lo->y);
        if(vx)*vx=lo->vicX+w*(hi->vicX-lo->vicX);
        if(vy)*vy=lo->vicY+w*(hi->vicY-lo->vicY);
        return true;
    }
    // Test 9: this line compared every phase with the start layout, so a correct pose ~.1 into the clip
    // read as a 0.5 m error. Now: the measured layout at the officer's phase, or none stated.
    void logLayout(const char* label,const Clip& c) const {
        const auto lo=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(actor,position(subject));
        const float pa=phaseOf(actor,first),pb=phaseOf(subject,second);
        float ex=0,ey=0;
        char expected[96];
        if(pa>=0.f && authoredAt(c,pa,ex,ey))sprintf_s(expected,"measured at officer phase %.2f %.2f, off %.2f m",ex,ey,std::hypot(lo.x-ex,lo.y-ey));
        else sprintf_s(expected,"no measured layout at this phase");
        char line[240];
        sprintf_s(line,"Tackle / %s / %s / officer %.3f subject %.3f / subject in officer frame %.2f %.2f / %s",
                  label,c.name,pa,pb,lo.x,lo.y,expected);
        fleetSample(line);
    }
    // Completion counts only if both roles were confirmed playing close to the
    // end, so a pair cut earlier is never completed on a late frame.
    bool confirmedNearEnd() const {return seen && lastSeen+700>=finish;}
    // 1 playing, 2 finished with both roles seen near the end, -1 otherwise.
    // tackleEnd: the running tackle, called in the tick observe() read, so its status is used; others read live.
    int playback(const Clip& c,ULONGLONG now,bool tackleEnd=false){
        if(now>=finish){
            if(confirmedNearEnd() || (tackleEnd && earlyEnd))return 2; // earlyEnd: the handoff wait runs on
            char line[136];
            sprintf_s(line,"Tackle / %s completion not observed / last confirmed %llu ms before the end",
                      c.name,seen && finish>lastSeen?finish-lastSeen:0ull);
            fleetSample(line);
            return -1;
        }
        if(now<checkAt)return 1;
        const bool a=tackleEnd?traced[0].playing:active(actor,first),b=tackleEnd?traced[1].playing:active(subject,second);
        if(!a || !b){
            // Final blend-out. tackleEnd: one role may end first; the handoff wait takes over.
            if(confirmedNearEnd() && (tackleEnd || (!a && !b)) && finish-now<=350)return 2;
            // Test 10 13:16:23 (back): the officer's clip ended 3094 ms in at .781 with the subject at
            // .795, both confirmed together before. Past takeoverPhase both have made contact: hand over
            // to the existing settle wait and prone fit (geometry checked there; full cuff clip still
            // required). Earlier or a subject loss stays an interruption.
            if(tackleEnd && seen && !a && traced[0].moved>=takeoverPhase && traced[1].moved>=takeoverPhase){
                if(!earlyEnd){
                    earlyEnd=true;
                    char line[160];
                    sprintf_s(line,"Tackle / %s officer clip ended early / last officer %.3f subject %.3f / %llu ms before finish / handoff",
                              c.name,traced[0].moved,traced[1].moved,finish-now);
                    fleetSample(line);
                }
                return 2;
            }
            // 00:39:20: lost ~3 s in after a clean contact. Phases, time left and last confirmation tell
            // an early natural end of one role from a takeover.
            char state[96],line[288];
            stateOf(subject,state,sizeof(state));
            sprintf_s(line,"Tackle / %s interrupted / officer %d subject %d / seen %d / phases %.3f %.3f / %llu ms before finish / last seen %llu ms ago / %s",
                      c.name,int(a),int(b),int(seen),phaseOf(actor,first),phaseOf(subject,second),finish-now,seen?now-lastSeen:0ull,state);
            fleetSample(line);
            return -1;
        }
        if(step==Step::Tackling)tackleObserved=true;
        if(step==Step::Cuffing)cuffObserved=true;
        if(!seen)logLayout("both roles observed",c);
        seen=true;lastSeen=now;checkAt=now+350;
        return 1;
    }
    // One end record per attempted pair, including unsuccessful staging.
    bool tackleObserved=false,cuffObserved=false;
    ULONGLONG controlReturned=0;
    void outcome(const char* status,const char* detail,ULONGLONG now) const {
        char note[256];
        const auto controlAt=controlReturned?controlReturned:now;
        _snprintf_s(note,sizeof(note),_TRUNCATE,
            "Tackle / outcome / %s / sector %u / both started %d / both cuff %d / control after %llu ms / %s",
            status,unsigned(sector),int(tackleObserved),int(cuffObserved),controlAt>=keyAt?controlAt-keyAt:0ull,detail);
        fleetSample(note);
    }
    Result advance(Ped me,Ped p,ULONGLONG now){
        if(step==Step::None)return Result::Failed;
        auto end=[&](const char* why){
            // Once the escape is cut in, the subject has broken free however it ends.
            const bool broke=step==Step::Bridging || step==Step::Escaping;
            // Test 9: the stored playback trace, the guard read that fired and live conflict evidence.
            char line[400],playNote[224],taskNote[96],guarded[96];
            traceText(playNote,sizeof(playNote),now);conflictText(taskNote,sizeof(taskNote));
            guarded[0]=0;
            if(guardNote[0])_snprintf_s(guarded,sizeof(guarded),_TRUNCATE," / guard %s / grappler %s",guardNote,grappler(p,me));
            _snprintf_s(line,sizeof(line),_TRUNCATE,"Tackle / ended / %s / step %u / no cuffs%s%s%s",why,static_cast<unsigned>(step),guarded,playNote,taskNote);
            fleetSample(line);
            if(broke){
                const ULONGLONG cut=bridgeEnd-bridgeMs;
                auto after=[&](ULONGLONG t){return t?static_cast<long long>(t-cut):-1ll;};
                sprintf_s(line,"Tackle / breakout evidence / ms after the cut, -1 never / officer ragdoll %lld / officer clip lost %lld / ended %lld",
                          after(officerFellAt),after(officerLostAt),after(now));
                fleetSample(line);
            }
            outcome(broke?"escape":"failed",why,now);
            reason=why;release();
            return broke?Result::Escaped:Result::Failed;
        };
        if(me!=actor || p!=subject)return end("actors changed");
        if(!exists(me) || !exists(p))return end("actor lost");
        if(IS_PED_DEAD_OR_DYING(me,FALSE) || IS_PED_DEAD_OR_DYING(p,FALSE))return end("actor dead or dying");
        observe(now); // both exist and are alive here
        // Same four reads in the same order; the note names the one that fired.
        if(const char* fired=detained(p)?"subject being arrested":detained(me)?"officer being arrested":
                             grappled(p)?"subject grappled":grappled(me)?"officer grappled":nullptr){
            guardNote=fired;return end("native interaction");
        }
        // Once released from the cuff's tail the officer may also step into a car; the subject's clip decides.
        if(!Escort::outsideVehicle(p) || (!officerFreed && !Escort::outsideVehicle(me)))return end("vehicle");
        char why[96]{};
        switch(step){
        case Step::Loading:{
            if(!vh::invoke<bool>(CustodyClips::ready,runDict) || !vh::invoke<bool>(CustodyClips::ready,proneDict))
                return now>=startBy?end("streaming timeout"):Result::Running;
            // Streamed: a moving or fleeing subject may still be chased until chaseBy.
            if(now>=chaseBy)return end("entry distance not reached");
            const auto a=position(me),b=position(p);
            const float gap=std::hypot(b.x-a.x,b.y-a.y),span=std::hypot(tackles[sector].x,tackles[sector].y);
            const bool chasing=gap>span+entryWindow; // see danger()
            if(const char* lost=chasing?refusal(me,p,minEntry):danger(me,p,minEntry)){
                // Test 7: tell a knockdown, a stopped officer and a slow stream apart.
                char state[96],line[224];
                stateOf(p,state,sizeof(state));
                sprintf_s(line,"Tackle / entry lost / %s / gap %.2f / %llu ms after keypress / %s",
                          lost,gap,now+streamMs-startBy,state);
                fleetSample(line);
                return end("running entry lost");
            }
            // An ambient task still ending would take the subject's clip back: stage once it settled.
            if(ambientBy){
                const bool ambientStillBusy=ambientBusy(p,false),early=ambientStillBusy && now<ambientBy;
                if(early && !lastAmbientEntry(gap))return Result::Running;
                char line[112];
                sprintf_s(line,"Tackle / subject ambient task %s / gap %.2f",
                          early?"still active / staged before the overrun":ambientStillBusy?"still active at staging":"ended",gap);
                fleetSample(line);
                ambientBy=0;
            }
            if(chasing)return Result::Running; // Still closing on the authored span.
            Fit f{};
            // The keypress sector first: its full start, or inside its span a measured entry frame of
            // the same clip. Then the sector the officer is in now. Only then a shorter rear clip.
            Clip use=tackles[sector];
            float from=0.f;
            int entry=-1;
            int got=approach(sector,gap,f,use,from,entry,why,sizeof(why));
            if(got!=1){
                const auto rel=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(p,a);
                const unsigned live=sectorOf(rel.x,rel.y);
                Fit g{};Clip other=tackles[live];float otherFrom=0.f;int otherEntry=-1;char otherWhy[96]{};
                if(live!=sector && approach(live,gap,g,other,otherFrom,otherEntry,otherWhy,sizeof(otherWhy))==1){
                    char line[176];
                    sprintf_s(line,"Tackle / approach now sector %u %s / officer at %.1f deg / gap %.2f / keypress %s %s",
                              live,tackles[live].name,std::atan2(rel.x,rel.y)*57.2957795f,gap,tackles[sector].name,why[0]?why:"no layout");
                    fleetSample(line);
                    sector=live;f=g;use=other;from=otherFrom;entry=otherEntry;got=1;
                }
            }
            if(got==1){
                // Fitted above.
            }else if(gap>=span-entryWindow){
                char line[160];
                sprintf_s(line,"Tackle / layout rejected / %s / %s",tackles[sector].name,why);
                fleetSample(line);
                return end("unsafe tackle layout");
            }else{
                // Close staging: already inside the authored span (e.g. a standing person a
                // few metres ahead). Use the authored tackle whose own span fits this gap with
                // the least turning; never stretch a clip or slide anyone metres. A person
                // standing still has no facing to keep, so only they may be turned past 80 deg.
                // A standing subject turns at most stillTurn, a moving one maxTurn; each role
                // moves at most closeWindow / 2; subject turning is weighted double.
                const bool still=!moving(p);
                const float window=closeWindow;
                const auto ls=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(p,a);
                int best=-1;float score=1e9f,shortest=1e9f;
                bool later=false;
                char reject[96]{};
                for(unsigned k=0;k<8;++k){
                    const float s=std::hypot(tackles[k].x,tackles[k].y);
                    shortest=(std::min)(shortest,s);
                    if(still && s<gap-window && subjectTurn(tackles[k],ls)<=stillTurn)later=true;
                    if(std::abs(gap-s)>window)continue;
                    Fit trial{};
                    if(!fit(tackles[k],window,true,trial,reject,sizeof(reject),still?stillTurn:maxTurn,officerLimit(gap)))continue;
                    if(trial.turnA+2.f*trial.turnB<score){score=trial.turnA+2.f*trial.turnB;best=static_cast<int>(k);f=trial;}
                }
                // R9: a standing subject at .73 m ended on "vehicle on path" of the back start, the only full
                // span in reach there. Only the keypress and live sectors' rows were tried; rear ones have none.
                // Before giving up only: the other sectors' rows through approach(), so the same maxTurn,
                // slide, floor, wall, vehicle and bystander checks; least turning wins, stage() reads it back.
                float altTurn=1e9f;
                const char* altName="none in reach";
                char altWhy[96]{};
                if(best<0 && still && !later){
                    const unsigned behind=sectorOf(ls.x,ls.y); // tried above, as was the keypress sector
                    for(unsigned k=0;k<8;++k){
                        if(k==sector || k==behind)continue;
                        Fit trial{};Clip clip=tackles[k];float clipFrom=0.f;int row=-1;char refused[96]{};
                        const int fits=approach(k,gap,trial,clip,clipFrom,row,refused,sizeof(refused));
                        if(fits==1 && trial.turnA+2.f*trial.turnB<score){
                            score=trial.turnA+2.f*trial.turnB;best=static_cast<int>(k);
                            f=trial;use=clip;from=clipFrom;entry=row;
                        }else if(fits<0 && trial.turnB<altTurn){
                            altTurn=trial.turnB;altName=tackles[k].name;std::memcpy(altWhy,refused,sizeof(altWhy));
                        }
                    }
                }
                if(best<0){
                    // Moving: a shorter layout may fit as the officer closes. Standing: only if
                    // one exists within the turn limit; never run on into the subject.
                    if(still?later:gap>shortest-window)return Result::Running;
                    // Test 10: "last" named only the final rear full start tried; the directed (keypress
                    // sector) refusal is what decided the approach, so it is logged too.
                    char line[480];
                    _snprintf_s(line,sizeof(line),_TRUNCATE,"Tackle / close staging unavailable / gap %.2f / officer at %.0f deg / subject still %d / last %s / %llu ms after keypress / directed %s %s / alternate %s %s",
                              gap,std::atan2(ls.x,ls.y)*57.2957795f,int(still),reject[0]?reject:"none in window",now+streamMs-startBy,
                              tackles[sector].name,why[0]?why:"no measured entry at this gap",altName,altWhy);
                    fleetSample(line);
                    return end(still?"no close layout for standing subject":"passed entry distance");
                }
                char line[176];
                sprintf_s(line,"Tackle / close staging / authored %s span %.2f / gap %.2f / using %s / subject still %d%s",
                          tackles[sector].name,span,gap,tackles[best].name,int(still),entry>=0?" / measured alternate":"");
                fleetSample(line);
                sector=static_cast<unsigned>(best);
                if(entry<0){use=tackles[sector];from=0.f;} // else the alternate's row, set above
            }
            if(entry>=0){
                const auto& e=entries[entry];
                char line[176];
                sprintf_s(line,"Tackle / directional entry / %s frame %d of %d / measured gap %.2f / gap %.2f / phase %.4f",
                          use.name,e.frame,e.last,e.gap,gap,from);
                fleetSample(line);
            }
            const auto& c=use;
            if(!retained && !IS_ENTITY_A_MISSION_ENTITY(p))retained=custodyRetain(p);
            tackleClip=c;entryFrom=from;
            steady(true);
            step=Step::Placing;
            if(const char* no=stage(f,c))return end(no);
            // Played after stage()'s yield: timings run from then, not from this tick's start.
            start(runDict,c,.125f,now+stagedMs,from);step=Step::Tackling;staged=f;
            char state[96],line[320];
            stateOf(p,state,sizeof(state));
            sprintf_s(line,"Tackle / started / %s / officer ATT %08X subject VIC %08X / %d ms / move %.2f m each / turn officer %.0f subject %.0f deg / %s / staged miss %.2f m, %u placements, %u frames, %llu ms / events held %d",
                      c.name,c.att,c.vic,c.ms,f.move,f.turnA*57.2957795f,f.turnB*57.2957795f,state,stagedMiss,stagedPlacements,stagedFrames,stagedMs,int(eventsBlocked));
            fleetSample(line);
            return Result::Running;
        }
        case Step::Tackling:{
            const Clip& t=tackleClip; // the full clip, or a measured entry frame of it
            // One playback status per tick for the pair, as observe(now) read it above (idea: group_watch in
            // skicarver522's VI-Emotes, implemented independently). No wait, write or step change lies between; every
            // restart below returns, so the next tick reads afresh. Phases and the handoff wait stay live reads.
            const bool officerPlays=traced[0].playing,subjectPlays=traced[1].playing;
            // A measured entry must really start mid-clip on both roles: a playing role that reads
            // nearer a frame-0 start than the requested one would make contact in the wrong place.
            if(!seen && entryFrom>0.f && now>=checkAt && now<finish){
                const float pa=phaseOf(actor,first),pb=phaseOf(subject,second);
                const float split=static_cast<float>(now-startedAt)/static_cast<float>(t.ms)+entryFrom*.5f;
                if((pa>=0.f && pa<split && officerPlays) || (pb>=0.f && pb<split && subjectPlays)){
                    char line[176];
                    sprintf_s(line,"Tackle / directional start not honoured / %s from %.4f / officer %.3f subject %.3f / expected above %.3f",
                              t.name,entryFrom,pa,pb,split);
                    fleetSample(line);
                    return end("directional start not honoured");
                }
            }
            // First check only: one synchronized restart of both roles on the staged marks.
            // No phase seek is used.
            if(!seen && !resynced && now>=checkAt && now<finish){
                const float pa=phaseOf(actor,first),pb=phaseOf(subject,second);
                if(pa>=0.f && pb>=0.f && std::abs(pa-pb)>skewMax && officerPlays && subjectPlays){
                    resynced=true;
                    if(const char* no=resync(t,pa,pb,now))return end(no);
                    return Result::Running;
                }
            }
            // Test 9: subject clips were lost at contact, after the first check had already passed, and
            // were only seen at the next 350 ms check, with the officer run on far past resyncAlong. Read
            // every tick from dropCheckMs (one start-up frame margin) until the one restart is spent,
            // seen or not: restartDropped() still refuses unless both are on/near their staged marks,
            // so a late loss is never dragged back. playback()'s near-end and completion guards stand.
            if(!resynced && (now>=startedAt+dropCheckMs || now>=checkAt) && now<finish && finish-now>350 &&
               officerPlays && !subjectPlays){
                resynced=true;
                if(const char* no=restartDropped(t,phaseOf(actor,first),now))return end(no);
                return Result::Running;
            }
            const int state=playback(t,now,true);
            if(state==1){
                if(const char* no=rejoinCheck())return end(no);
                return Result::Running;
            }
            if(state<0)return end("tackle interrupted");
            // Hand over only once neither role is still mid-clip (bounded wait). handoff: already decided, this
            // tick only reads the slide's obstruction answers (see onlySubjectThere).
            if(!handoff){
                const float pa=phaseOf(actor,first),pb=phaseOf(subject,second);
                const bool officerMid=pa>=0.f && pa<settledPhase && active(actor,first);
                const bool subjectMid=pb>=0.f && pb<settledPhase && active(subject,second);
                if(officerMid || subjectMid){
                    const float lag=officerMid && subjectMid?(std::min)(pa,pb):officerMid?pa:pb;
                    if(!settleBy){
                        settleBy=now+settleMs;waitPhase=lag;
                        char line[136];
                        sprintf_s(line,"Tackle / handoff waits / officer %.3f subject %.3f",pa,pb);
                        fleetSample(line);
                    }
                    if(now<settleBy)return Result::Running;
                    const bool advancing=lag>waitPhase+stallBand;
                    if(advancing && !extended){
                        // Still playing out: its remaining authored time, bounded.
                        extended=true;waitPhase=lag;
                        const auto left=static_cast<ULONGLONG>(static_cast<float>(t.ms)*(1.f-lag))+100;
                        settleBy=now+(std::min)(left,extendMs);
                        char line[136];
                        sprintf_s(line,"Tackle / handoff wait extended / officer %.3f subject %.3f / %llu ms",pa,pb,settleBy-now);
                        fleetSample(line);
                        return Result::Running;
                    }
                    char line[160];
                    if(officerMid==subjectMid || lag<takeoverPhase){
                        sprintf_s(line,"Tackle / handoff phases still apart / officer %.3f subject %.3f",pa,pb);
                        fleetSample(line);
                        return end("tackle roles out of phase at handoff");
                    }
                    // One role done, the other held past takeoverPhase: the prone fit below decides.
                    sprintf_s(line,"Tackle / handoff takes over %s %s at %.3f",advancing?"slow":"stalled",officerMid?"officer":"subject",lag);
                    fleetSample(line);
                }
            }
            if(!handoff)logLayout("tackle finished",t);
            handoff=true;probeWait=false;
            for(auto& o:slideProbes)o.poll();
            const auto& c=cuffs[cuff];
            Fit f{};
            bool slid=false;
            if(!fit(c,proneWindow,false,f,why,sizeof(why))){
                // Real end geometry, both ways round, for the field log. Both roles on the
                // opposite side of the authored layout is a mirrored handoff: never turned 180,
                // slid about the midpoint when tightly bounded and clear (mirror()).
                const auto lo=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(actor,position(subject));
                const auto ls=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(subject,position(actor));
                const float turnA=std::abs(signedWrap(std::atan2(lo.x,lo.y)-std::atan2(c.x,c.y))),turnB=subjectTurn(c,ls);
                const bool mirrored=turnA>1.5708f && turnB>1.5708f;
                char refused[96]{};
                // Test 11: two coherent headings, but the roots finished at a
                // diagonal (59/83 degrees). Realign the pair about their midpoint
                // instead of rotating either actor 83 degrees. Limit a diagonal
                // correction to half a metre per role, with the same collision,
                // ground and relative-heading checks as the mirrored handoff.
                const bool diagonal=!mirrored && turnA>.70f && turnB>.70f && distance(position(actor),position(subject))<=1.1f;
                slid=(mirrored || diagonal) && mirror(c,f,refused,sizeof(refused)) && (mirrored || f.move<=.50f);
                if(probeWait)return Result::Running;
                char line[400];
                _snprintf_s(line,sizeof(line),_TRUNCATE,"Tackle / prone fit refused / %s / %s / subject at %.2f %.2f expected %.2f %.2f / officer at %.2f %.2f expected %.2f %.2f / relative heading %.0f authored %.0f deg%s%s",
                          slid?(mirrored?"mirrored handoff realigned":"diagonal handoff realigned"):mirrored?"mirrored handoff":"outside limits",why,lo.x,lo.y,c.x,c.y,ls.x,ls.y,c.vicX,c.vicY,
                          signedWrap(std::atan2(ls.x,ls.y)-std::atan2(lo.x,lo.y)-3.14159265f)*57.2957795f,turnOf(c)*57.2957795f,
                          mirrored && !slid?" / realign refused / ":"",mirrored && !slid?refused:"");
                fleetSample(line);
                if(!slid)return end(mirrored?"prone handoff mirrored":"prone layout unavailable");
            }
            // Up to proneWindow / 2 each: never through a wall, car or person (mirror() checks its own).
            bool inPlace=false;
            if(!slid && f.move>.06f){
                const auto a=position(actor),b=position(subject);
                bool nearA=false,nearB=false;
                const bool stopA=blocked(a,f.a,false,why,sizeof(why),&nearA);
                const bool stopB=(!stopA || nearA) && blocked(b,f.b,false,why,sizeof(why),&nearB);
                if(probeWait)return Result::Running;
                if(stopA || stopB){
                    // Small residual gap after a completed pair. Turn on the spot, never
                    // translate through the third person. Both underlying marks must be safe.
                    if(f.move<=.12f && (!stopA || nearA) && (!stopB || nearB) && !custodyWall(a,b)){
                        inPlace=true;f.move=0;
                        fleetSample("Tackle / prone cuff in place / nearby person / no translation");
                    }else{
                        char line[160];
                        sprintf_s(line,"Tackle / prone fit refused / slide blocked / %s / correction %.2f m",why,f.move);
                        fleetSample(line);
                        return end("prone layout blocked");
                    }
                }
            }
            // Close enough: hold the poses rather than snap. Otherwise one bounded correction.
            if(inPlace || slid || f.move>.06f || f.turnA>.14f || f.turnB>.14f){
                place(f);
                const auto lo=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(actor,position(subject));
                const auto ls=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(subject,position(actor));
                const float limit=inPlace?.241f:placeTolerance;
                if(!(std::hypot(lo.x-c.x,lo.y-c.y)<=limit &&
                     std::hypot(ls.x-c.vicX,ls.y-c.vicY)<=limit))
                    return end("cuff marks not held");
            }
            // The single roll for this tackle, only now that the cuff pair starts.
            resists=resistance.roll()!=0;resistance.variant=0;
            start(proneDict,c,.125f,now);if(!resists)finish-=cuffSkipMs;
            cutAt=now+static_cast<ULONGLONG>(cutMs[cuff]);step=Step::Cuffing;
            settleBy=0;extended=false;waitPhase=-1.f;rejoinPending=false;handoff=false;
            for(auto& r:traced)r.moved=r.last=-1.f; // the tackle clip's phases say nothing about the cuff's
            char line[200];
            sprintf_s(line,"Tackle / prone cuff started / %s / resists %d of %u%% / correction %.2f m / turn %.0f %.0f deg",
                      c.name,int(resists),resistance.percent,f.move,f.turnA*57.2957795f,f.turnB*57.2957795f);
            fleetSample(line);
            return Result::Running;
        }
        case Step::Cuffing:{
            const auto& c=cuffs[cuff];
            const float a=phaseOf(actor,first),b=phaseOf(subject,second);
            // Officer released early: only the subject's clip counts now. No root or phase-gap check (the
            // officer may walk off); losing the subject's clip before its final blend gets the one
            // resumeSubject(), else ends with no cuffs.
            if(officerFreed){
                const bool plays=active(subject,second);
                if(rejoinPending){
                    // Unconfirmed: they must still lie where the clip was lost.
                    const auto at=position(subject);
                    const float drift=std::hypot(at.x-provenSpot.x,at.y-provenSpot.y);
                    if(drift>resumeDrift || std::abs(at.z-provenSpot.z)>resumeDrift){
                        char line[112];
                        sprintf_s(line,"Tackle / prone cuff resume refused / subject moved %.2f m / subject %.4f",drift,b);
                        fleetSample(line);
                        return end("prone cuff interrupted");
                    }
                }
                if(plays && b>=0.f && now<finish){
                    // A resume may read its old phase until checkAt; only a measured advance confirms it.
                    const bool advanced=b>resumeFrom+resumeAdvance;
                    if(rejoinPending && advanced){
                        rejoinPending=false;
                        char line[96];
                        sprintf_s(line,"Tackle / prone cuff resume confirmed / subject %.4f",b);
                        fleetSample(line);
                    }
                    if(!rejoinPending){
                        if(b+stallBand<proven)rewound=true;
                        else{proven=(std::max)(proven,b);provenSpot=position(subject);}
                    }
                }
                if(rejoinPending && now<checkAt)return Result::Running;
                if(resumeFrom>=0.f && (rejoinPending || rewound)){
                    char line[112];
                    sprintf_s(line,"Tackle / prone cuff resume not held / playing %d subject %.4f from %.4f",int(plays),b,resumeFrom);
                    fleetSample(line);
                    return end("prone cuff interrupted");
                }
                if(plays && now<finish)lastSeen=now; // as playback(): only confirmations before the end count
                if(now<finish){
                    if(plays || finish-now<=350)return Result::Running;
                    char line[136];
                    sprintf_s(line,"Tackle / prone cuff subject lost after officer release / subject %.3f / %llu ms before finish",b,finish-now);
                    fleetSample(line);
                    if(resumeSubject(now))return Result::Running;
                    return end("prone cuff interrupted");
                }
                if(lastSeen+700<finish){
                    char line[136];
                    sprintf_s(line,"Tackle / %s completion not observed / last confirmed %llu ms before the end",c.name,finish-lastSeen);
                    fleetSample(line);
                    return end("prone cuff interrupted");
                }
                // R10: a resumed clip gone or unreadable at the end counts only if it was read settled. Still
                // playing mid-clip, it gets the bounded settle wait below.
                if(resumeFrom>=0.f && !(plays && b>=0.f && b<cuffSettled(c)) && (std::max)(proven,traced[1].moved)<cuffSettled(c)){
                    char line[128];
                    sprintf_s(line,"Tackle / prone cuff resume not settled / playing %d subject %.4f last moved %.4f",int(plays),b,traced[1].moved);
                    fleetSample(line);
                    return end("prone cuff interrupted");
                }
                // Past finish: the settle wait and award below, unchanged (the officer is not mid-clip).
            }
            // At each confirmation: still together and in step.
            if(!officerFreed && seen && now>=checkAt && now<finish){
                const float rootGap=distance(position(actor),position(subject));
                // R20: the officer's own clip steps back near its end: a completed R19 pair finished 2.05 m apart, and
                // one at .72 and .77 was ended for 1.53 m. Wider only once both roles are past .65.
                if(rootGap>(a>=.65f && b>=.65f?1.9f:1.5f)){
                    char line[112];
                    sprintf_s(line,"Tackle / prone cuff drift / roots %.2f m apart",rootGap);
                    fleetSample(line);
                    return end("pair drifted apart");
                }
                if(a>=0.f && b>=0.f && std::abs(a-b)>.05f){
                    char line[112];
                    sprintf_s(line,"Tackle / prone cuff phase gap / officer %.4f subject %.4f",a,b);
                    fleetSample(line);
                    return end("pair out of phase");
                }
            }
            if(resists && seen){
                const bool reached=a>=cutPhase[cuff] && b>=cutPhase[cuff];
                // Phases unreadable or one role lagging: the authored time, bounded.
                if(reached || (now>=cutAt && (a<0.f || b<0.f)) || now>=cutAt+400){
                    // Never bridge out of a pair that already stopped.
                    if(!active(actor,first) || !active(subject,second))return end("prone cuff interrupted");
                    char line[240];
                    sprintf_s(line,"Tackle / mid-cuff escape / %s cut at officer %.4f subject %.4f target %.4f / %s requested from %.4f, hold 1, %.1f s blend, both roles",
                              c.name,a,b,cutPhase[cuff],escape.name,frame9,bridge);
                    fleetSample(line);
                    // Same layout as prone_arrest: no re-placement across the cut. Playing from frame 9
                    // (Test 6: the start phase is honoured; resuming a held V4 dropped the officer).
                    start(proneDict,escape,bridge,now,frame9,1.f);
                    step=Step::Bridging;bridgeEnd=now+bridgeMs;bridgeSampled=false;
                    return Result::Running;
                }
            }
            if(!officerFreed && !resists && seen && now<finish && finish-now<=cuffTrimMs){
                const float trim=1.f-cuffShare(cuffTrimMs+cuffSkipMs,c); // v2 .6471 (full length .8235)
                if(a>=0.f && b>=0.f && std::abs(a-b)<=skewMax && (std::min)(a,b)>=trim-skewMax &&
                   active(actor,first) && active(subject,second) && distance(position(actor),position(subject))<=1.5f){
                    officerFreed=true;controlReturned=now;
                    freedPhase=proven=b;provenSpot=position(subject);
                    vh::invoke<void>(CustodyClips::stop,actor,dict,first,.25f);
                    char line[160];
                    sprintf_s(line,"Tackle / prone cuff officer released / %s / officer %.4f subject %.4f / %llu ms before finish",
                              c.name,a,b,finish-now);
                    fleetSample(line);
                    return Result::Running;
                }
            }
            if(!officerFreed){
                const int state=playback(c,now);
                if(state==1)return Result::Running;
                if(state<0)return end("prone cuff interrupted");
            }
            if(resists)return end("escape cut not reached");
            // 22:52:20: completed on the timer with the NPC still in its ground motion. Hand contact and
            // the ground motion end with the clips: complete once both settled, bounded, else no cuffs.
            {
                const bool officerMid=!officerFreed && a>=0.f && a<cuffSettled(c) && active(actor,first);
                const bool subjectMid=b>=0.f && b<cuffSettled(c) && active(subject,second);
                // A clip that is gone also reads "not mid". Lost before its final stretch during this
                // wait, it was interrupted, not completed. Never-readable phases keep the timed path.
                const float finalStretch=1.f-cuffShare(700+cuffSkipMs,c)-skewMax; // v2 .712 (full length .888)
                for(int i=officerFreed?1:0;i<2;++i)
                    if(!traced[i].playing && traced[i].moved>=0.f && traced[i].moved<finalStretch){
                        char line[136];
                        sprintf_s(line,"Tackle / prone cuff %s lost during end wait / last moved %.3f",i?"subject":"officer",traced[i].moved);
                        fleetSample(line);
                        return end("prone cuff interrupted");
                    }
                if(officerMid || subjectMid){
                    const float lag=officerMid && subjectMid?(std::min)(a,b):officerMid?a:b;
                    char line[136];
                    if(!settleBy){
                        settleBy=now+extendMs;waitPhase=lag;
                        sprintf_s(line,"Tackle / prone cuff end waits / officer %.3f subject %.3f",a,b);
                        fleetSample(line);
                    }
                    if(now<settleBy)return Result::Running;
                    if(!extended && lag>waitPhase+stallBand){
                        // Late, not stalled: its remaining authored time, once and bounded, as at the handoff.
                        extended=true;
                        const auto rest=static_cast<ULONGLONG>(static_cast<float>(c.ms)*(1.f-lag))+100;
                        settleBy=now+(std::min)(rest>cuffSkipMs?rest-cuffSkipMs:100ull,extendMs);
                        sprintf_s(line,"Tackle / prone cuff end wait extended / officer %.3f subject %.3f / %llu ms",a,b,settleBy-now);
                        fleetSample(line);
                        return Result::Running;
                    }
                    sprintf_s(line,"Tackle / prone cuff end not reached / officer %.3f subject %.3f",a,b);
                    fleetSample(line);
                    return end("prone cuff end not reached");
                }
            }
            outcome("cuff","animation complete",now);
            logLayout("prone cuff finished",c);
            release(true);
            return Result::Cuffed;
        }
        case Step::Bridging:{
            const float a=phaseOf(actor,first),b=phaseOf(subject,second);
            if(now<bridgeEnd){
                // One mid-blend reading for the log; the decision waits for the end.
                if(!bridgeSampled && now+200>=bridgeEnd){
                    bridgeSampled=true;
                    // Requested playing (hold 1): by now it should read frame 9 plus the time since the cut
                    // (Test 10 read .110 at ~200 ms, as expected, against "requested .0662").
                    const float expected=frame9+static_cast<float>(now+bridgeMs-bridgeEnd)/static_cast<float>(escape.ms);
                    char line[144];
                    sprintf_s(line,"Tackle / bridge sample / officer %.4f subject %.4f / requested %.4f / expected playing %.4f",a,b,frame9,expected);
                    fleetSample(line);
                }
                return Result::Running;
            }
            const bool playingA=active(actor,first),playingB=active(subject,second);
            const char* decision=nullptr;
            float from=frame9;
            bool restart=true;
            // Test 10 13:16:08: the first tick after the blend (+422 ms since the cut) already read the
            // officer stopped, subject playing .160: the same one-shot reacquire as in Escaping.
            if(!playingA && playingB && !reacquired){
                if(const char* no=reacquireOfficer(now))return end(no);
                step=Step::Escaping;
                return Result::Running;
            }
            if(!playingA || !playingB)return end("bridge roles not playing");
            if(a<0.f || b<0.f)decision="phase unreadable / resumed both from frame 9";
            else if(std::abs(a-frame9)<=heldBand && std::abs(b-frame9)<=heldBand)decision="held near frame 9 / resumed both";
            else if(a>frame9+heldBand && b>frame9+heldBand && std::abs(a-b)<=.05f){
                decision="already advancing / not restarted";restart=false;
            }else if(a<=heldBand && b<=heldBand){decision="held at frame 0, start phase unsupported / both from frame 0";from=0.f;}
            else{
                char line[136];
                sprintf_s(line,"Tackle / bridge phases disagree / officer %.4f subject %.4f / requested %.4f",a,b,frame9);
                fleetSample(line);
                return end("bridge phases disagree");
            }
            if(restart)start(proneDict,escape,.0625f,now,from,1.f);
            else{
                finish=now+static_cast<ULONGLONG>(static_cast<float>(escape.ms)*(1.f-(std::min)(a,b)));
                checkAt=now+350;
            }
            seen=true;lastSeen=now;step=Step::Escaping;
            char line[200];
            sprintf_s(line,"Tackle / bridge end / officer %.4f subject %.4f / requested %.4f / %s / %llu ms left",
                      a,b,frame9,decision,finish-now);
            fleetSample(line);
            return Result::Running;
        }
        case Step::Escaping:{
            // Per tick, once, evidence-limited to the officer's role (see reacquireOfficer()).
            if(!reacquired && seen && now<finish && finish-now>350 && !active(actor,first) && active(subject,second)){
                if(const char* no=reacquireOfficer(now))return end(no);
                return Result::Running;
            }
            const int state=playback(escape,now);
            if(state==1){
                if(const char* no=rejoinCheck())return end(no);
                return Result::Running;
            }
            if(state<0)return end("breakout interrupted");
            outcome("escape","animation complete",now);
            logLayout("breakout finished",escape);
            reason="breakout completed"; // patrol.cpp tells completion from an interrupted breakout
            release();
            return Result::Escaped;
        }
        default:return end("unknown step");
        }
    }
    // Per frame, from the patrol loop: no player movement and no capsule push
    // while the pair plays. Running freely while closing in.
    void guard(Ped me) const {
        obstructionProbe.poll(); // evidence only, also for the standing pair and after an attempt ended
        if(step==Step::None || step==Step::Loading || me!=actor)return;
        if(!officerFreed)CustodyClips::guardPairInputs();
        if(exists(subject) && vh::runtime.exists(CustodyClips::apart))
            vh::invoke<void>(CustodyClips::apart,actor,subject,TRUE);
    }
    // Only our own clips, our claim and our dictionaries.
    // keepSubject: a completed cuff leaves the subject's clip to end on its own (ground motion).
    void release(bool keepSubject=false){
        if(step==Step::None && !loaded)return;
        if(first && !officerFreed && exists(actor) && !IS_ENTITY_DEAD(actor))vh::invoke<void>(CustodyClips::stop,actor,dict,first,.0625f);
        if(second && exists(subject) && !IS_ENTITY_DEAD(subject) && !(keepSubject && active(subject,second)))
            vh::invoke<void>(CustodyClips::stop,subject,dict,second,.0625f);
        if(exists(subject) && !IS_ENTITY_DEAD(subject)){
            if(ragdollOff)vh::invoke<void>(canRagdoll,subject,TRUE);
            if(impactOff)vh::invoke<void>(impactRagdoll,subject,TRUE);
            if(eventsBlocked)vh::invoke<void>(blockAmbientEvents,subject,FALSE);
        }
        custodyRelease(subject,retained);
        if(loaded){vh::invoke<void>(CustodyClips::drop,runDict);vh::invoke<void>(CustodyClips::drop,proneDict);}
        const unsigned keep=cuff;
        const char* last=reason;
        const bool measured=directional;
        *this={};
        cuff=keep;reason=last;directional=measured;
    }
};
Tackle tackle;
