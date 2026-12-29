// What vr.c makes of the headset's numbers, against the plain way: a point of the world is placed from the game's camera with
// OpenXR's own axes and turned into each eye's picture; the game's camera with the head (vr_ApplyHead), the view of it and the
// eye's matrix have to give the same place. 20000 heads, eyes (also turned outwards) and points.
#include "vr/vr.c"

static int s_bad;
static double Rnd(double lo, double hi) { return lo + (hi - lo) * (rand() / (double)RAND_MAX); }

typedef struct { double m[3][3], t[3]; } Rigid;
static Rigid FromPose(XrPosef p)
{
    const double x = p.orientation.x, y = p.orientation.y, z = p.orientation.z, w = p.orientation.w;
    return (Rigid){{{1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)},
                    {2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)},
                    {2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)}},
                   {p.position.x, p.position.y, p.position.z}};
}
static void Back(const Rigid* r, const double in[3], double out[3])   // to the pose's own axes
{
    for (int i = 0; i < 3; i++)
        out[i] = r->m[0][i] * (in[0] - r->t[0]) + r->m[1][i] * (in[1] - r->t[1]) + r->m[2][i] * (in[2] - r->t[2]);
}
static XrPosef Pose(double turn, double move)
{
    XrPosef p;
    double q[4] = {Rnd(-turn, turn), Rnd(-turn, turn), Rnd(-turn, turn), 1}, n = sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + 1);
    p.orientation = (XrQuaternionf){(f32)(q[0] / n), (f32)(q[1] / n), (f32)(q[2] / n), (f32)(q[3] / n)};
    p.position = (XrVector3f){(f32)Rnd(-move, move), (f32)Rnd(-move, move), (f32)Rnd(-move, move)};
    return p;
}
static void Picture2(const XrFovf* f, const double eye[3], double* x, double* y)   // -1..1, y down
{
    const double l = tan(f->angleLeft), r = tan(f->angleRight), u = tan(f->angleUp), d = tan(f->angleDown);
    *x = (2 * eye[0] / -eye[2] - (r + l)) / (r - l);
    *y = -(2 * eye[1] / -eye[2] - (u + d)) / (u - d);
}
static void Same(const char* what, double x, double y, const f32 got[3])
{
    const double gx = got[0] / got[2], gy = got[1] / got[2];
    if (!(fabs(gx - x) < 2e-3) || !(fabs(gy - y) < 2e-3) || !(got[2] > 0))
        if (s_bad++ < 10)
            printf("%s: %f %f, should be %f %f\n", what, gx, gy, x, y);
}

int main(void)
{
    static Camera camera;
    Viewport* vp = &g_Viewports[0];
    vp->active = 1;
    vp->camera = &camera;
    g_halAspect = 1.3333334f;
    s_running = 1;
    int seen = 0, inView = 0, onIt = 0;
    for (int n = 0; n < 20000; n++) {
        const XrPosef head = Pose(1.0, 0.4), ship = Pose(3.0, 0);
        const Rigid h = FromPose(head);
        for (int e = 0; e < 2; e++) {
            const XrPosef turn = Pose(0.1, 0);    // canted
            const double off[3] = {e ? 0.032 : -0.032, 0, 0};
            // quaternion of head * turn
            const XrQuaternionf a = head.orientation, b = turn.orientation;
            s_views[e].pose.orientation = (XrQuaternionf){
                a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
            f32* p = &s_views[e].pose.position.x;
            for (int i = 0; i < 3; i++)
                p[i] = (f32)(h.t[i] + h.m[i][0] * off[0]);
            s_views[e].fov = (XrFovf){(f32)-Rnd(0.6, 1.0), (f32)Rnd(0.6, 1.0), (f32)Rnd(0.6, 0.9), (f32)-Rnd(0.6, 0.9)};
        }
        MakeEyes(&head);

        // the ship's camera somewhere: its matrix in the game's axes
        Place(&ship, &camera.view);
        camera.view.t = (HalVec3){(f32)Rnd(-100, 100), (f32)Rnd(-20, 0), (f32)Rnd(-100, 100)};
        hal_MtxInverse(&vp->view.matrix, &camera.view);
        const HalMatrix was = camera.view;
        vp->view.hal.fovDeg = 65.0f;
        g_Viewports[0].camera->mode = CAMMODE_COCKPIT;    // from outside it stands back (StandBack)
        vr_ApplyHead(1);

        const int e = n & 1;
        // a point before the eye, in metres in the room's axes; and the same one in the game
        const double d = exp(Rnd(0, 8)), at[3] = {Rnd(-0.6, 0.6) * d, Rnd(-0.6, 0.6) * d, -d};
        const Rigid eye = FromPose(s_views[e].pose);
        double room[3], seenAt[3], x, y;
        for (int i = 0; i < 3; i++)
            room[i] = eye.m[i][0] * at[0] + eye.m[i][1] * at[1] + eye.m[i][2] * at[2] + eye.t[i];
        Back(&eye, room, seenAt);
        Picture2(&s_views[e].fov, seenAt, &x, &y);
        for (int kind = VR_VIEW_WORLD; kind <= VR_VIEW_COCKPIT; kind++) {
            const f32 units = s_units * (kind == VR_VIEW_COCKPIT ? COCKPIT_SCALE : 1.0f);
            HalVec3 inShip = {(f32)(room[0] * units), (f32)(-room[1] * units), (f32)(-room[2] * units)}, world, v;
            hal_MtxTransformPoint(&was, &inShip, &world);
            vr_SetView(kind);
            hal_MtxTransformPoint(&vp->view.matrix, &world, &v);
            const f32 (*m)[4] = kind == VR_VIEW_COCKPIT ? vr_Eye(e)->cockpit : vr_Eye(e)->world;
            f32 got[3];
            for (int i = 0; i < 3; i++)
                got[i] = m[i][0] * v.x + m[i][1] * v.y + m[i][2] * v.z + m[i][3];
            if (d > 3 || kind == VR_VIEW_COCKPIT)
                Same(kind ? "cockpit" : "world", x, y, got);
            // what an eye sees must not be left out by the game
            if (kind == VR_VIEW_WORLD && fabs(x) < 1 && fabs(y) < 1 && d > 3) {
                seen++;
                const f32 high = tanf(vp->view.hal.fovDeg * 0.008726646f);
                inView += v.z > 0 && fabsf(v.y / v.z) <= high && fabsf(v.x / v.z) <= high * g_halAspect;
            }
            if (kind == VR_VIEW_COCKPIT) {        // and back to the ship, for the gauges
                f32 back[3];
                vr_InShip(&v.x, back);
                if (fabs(back[0] - room[0]) + fabs(back[1] + room[1]) + fabs(back[2] + room[2]) > 1e-3 * (1 + 40 * d / 100) + d * 1e-4 && s_bad++ < 10)
                    printf("vr_InShip: %f %f %f, should be %f %f %f\n", back[0], back[1], back[2], room[0], -room[1], -room[2]);
            }
        }
        // the HUD: a direction from the ship's camera at a distance
        if (-room[2] > 0.5) {
            const f32 dist = (f32)-room[2], dir[2] = {(f32)(room[0] / dist), (f32)(-room[1] / dist)};
            f32 got[3];
            for (int i = 0; i < 3; i++)
                got[i] = vr_Eye(e)->hud[i][0] * dir[0] + vr_Eye(e)->hud[i][1] * dir[1] + vr_Eye(e)->hud[i][2] + vr_Eye(e)->hud[i][3] / dist;
            Same("hud", x, y, got);
        }
        vr_SetView(VR_VIEW_HUD);
        if (vp->view.hal.fovDeg != 65.0f)
            s_bad++, printf("the HUD's field of view\n");
        vr_ApplyHead(0);
        if (memcmp(&was, &camera.view, sizeof was) || vp->view.hal.fovDeg != 65.0f || !vr_World() || vr_World())
            s_bad++, printf("the camera was not put back\n");
        // a film that starts as a picture on the screen (vr_Grow): first each of its points is there, for both eyes; at last
        // the eyes see it as any other
        {
            HalView film = {0};
            film.matrix = vp->view.matrix;
            film.fovDeg = (f32)Rnd(30, 80);
            const typeof(g_halModeHeight) mode = g_halModeHeight;
            film.height = g_halModeHeight = 480;
            const double tall = tan(film.fovDeg * 0.008726646), z = exp(Rnd(-3, 5)), px = Rnd(-1, 1), py = Rnd(-1, 1);
            HalVec3 inFilm = {(f32)(px * tall * s_aspect * z), (f32)(py * tall * z), (f32)z}, world, v;
            hal_MtxTransformPoint(&was, &inFilm, &world);
            vr_Grow(0);
            vr_Scene(&film, VR_SCENE_FILM);
            hal_MtxTransformPoint(&film.matrix, &world, &v);
            const double onScreen[3] = {px * SCREEN_WIDTH / 2, -py * SCREEN_WIDTH / s_aspect / 2, -SCREEN_DISTANCE};
            Back(&eye, onScreen, seenAt);
            if (seenAt[2] < -0.3) {
                f32 got[3];
                Picture2(&s_views[e].fov, seenAt, &x, &y);
                for (int i = 0; i < 3; i++)
                    got[i] = vr_Eye(e)->world[i][0] * v.x + vr_Eye(e)->world[i][1] * v.y + vr_Eye(e)->world[i][2] * v.z + vr_Eye(e)->world[i][3];
                if (fabs(x) < 1.2 && fabs(y) < 1.2)
                    onIt++, Same("on the screen", x, y, got);
            }
            vr_SceneEnd(&film);
            vr_Grow(0.9999f);
            vr_Scene(&film, VR_SCENE_FILM);
            for (int i = 0; i < 12; i++)
                if (fabsf(vr_Eye(e)->world[i / 4][i % 4] - s_eyes[e].world[i / 4][i % 4]) > 1e-3f && s_bad++ < 10)
                    printf("grown: %d is %f, should be %f\n", i, vr_Eye(e)->world[i / 4][i % 4], s_eyes[e].world[i / 4][i % 4]);
            vr_SceneEnd(&film);
            vr_World();
            g_halModeHeight = mode;
            s_shown.kind = -1;
            s_shown.scale = s_shown.rects = s_shown.grown = 1.0f;
        }
    }
    if (onIt < 1000)
        s_bad++, printf("only %d points of the film\n", onIt);
    if (inView < seen)
        s_bad++, printf("the game leaves out %d of %d points\n", seen - inView, seen);
    printf(s_bad ? "eyes: %d wrong\n" : "eyes: ok (%d)\n", s_bad ? s_bad : seen);
    return s_bad != 0;
}
