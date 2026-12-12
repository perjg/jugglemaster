/*
 * JMLib - Portable JuggleMaster Library
 * Version 2.1
 * (C) Per Johan Groland 2000-2008, Gary Briggs 2003
 *
 * Based on JuggleMaster Version 1.60
 * Copyright (c) 1995-1996 Ken Matsuoka
 *
 * JuggleSaver support based on Juggler3D
 * Copyright (c) 2005-2008 Brian Apps <brian@jugglesaver.co.uk>
 *
 * You may redistribute and/or modify JMLib under the terms of the
 * Modified BSD License as published in various places online or in the
 * COPYING.jmlib file in the package you downloaded.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT  ANY  WARRANTY;  without   even  the  implied  warranty  of
 * MERCHANTABILITY or  FITNESS FOR A PARTICULAR PURPOSE.   See the
 * Modified BSD License for more details.
 */

#ifdef JUGGLESAVER_SUPPORT

#include "jmlib.h"
#include "jugglesaver/jugglesaver.h"
#include "jugglesaver/gltrackball.h"
#include "render_jm_flat.h"
#include "jugglesaver/render_common.h"
#include <time.h>
#include <ctype.h>
//#include <sys/time.h>

char* toupper_strdup(const char* s) {
  char* res = new char[strlen(s) + 1];

  char* dest = res;

  while (*s) {
    *dest = toupper(*s);
    s++;
    dest++;
  }

  *dest = 0;
  return res;
}

JMLibWrapper::JMLibWrapper() : render_mode(RENDERING_OPENGL_3D), trackball(NULL),
  imageWidth(480), imageHeight(400), SpinSpeed(0.0f), TranslateSpeed(0.0f),
  SavedSpinSpeed(20.0f), SavedTranslateSpeed(0.0f), spin(FALSE), JuggleSpeed(JS_SPEED_DEF),
  currentPattern(NULL), currentName(NULL), currentHr(HR_DEF), currentDr(DR_DEF), styleName("Normal"),
  userMirror(FALSE), inRoutine(false), smoothChanges(FALSE), randomObjectType(OBJECT_BALL), objectType(OBJECT_TYPE_DEFAULT),
  patternStyleKind(OBJECT_DEFAULT), patternStyle(OBJECT_STYLE_RANDOM), randomDecoration(rand()),
  clubDecoration(DECORATION_STANDARD)
{
  for (int kind = 0; kind < 4; kind++) {
    objectStyles[kind] = OBJECT_STYLE_RANDOM;
    randomStyles[kind] = rand();
  }
  jm = static_cast<JuggleMaster*>(JMLib::alloc_JuggleMaster());
  js = static_cast<JuggleSaver*>(JMLib::alloc_JuggleSaver());

  registerRoutineStyles();

  jm_flat = new JMFlatOpenGL(jm);

  jmState.TranslateAngle = 0.0f;
  jmState.SpinAngle = 0.0f;
  jmState.UseJMJuggler = true;
  jmState.paths = NULL;

  // active must always start in JuggleSaver mode to ensure complete
  // initialization of the rendering engine.
  // Rendering will switch to JuggleMaster automatically on drawing
  // the first frame
  firstFrame = true;
  active = js;
  SetCameraExtraZoom(0.3f);

  fixedFrameRate = 0.0f;
  lastFrameTime = 0;
  haveLastFrameTime = FALSE;
}

void JMLibWrapper::setFixedFrameRate(float fps) {
  fixedFrameRate = fps;
  // Wall-clock stepping restarts cleanly when unpinned
  haveLastFrameTime = FALSE;
  js->setFixedFrameRate(fps);
}

void JMLibWrapper::initialize() {
 jm->initialize();
 js->initialize();
 jmState.trackball = js->state.trackball;
 trackball = jmState.trackball;

 // initialize() parses the pending pattern (re-rolling unspecified object
 // types), so the snapshot and any override must be applied here too
 captureOriginalObjectTypes();
 applyObjectTypeOverride();
}

JMLibWrapper::~JMLibWrapper() {
  shutdown();
}

void JMLibWrapper::shutdown() {
  delete jm;
  jm = NULL;
  delete js;
  js = NULL;
  delete jm_flat;
  jm_flat = NULL;
  delete[] currentPattern;
  currentPattern = NULL;
  delete[] currentName;
  currentName = NULL;
  // aliases js->state.trackball, which JuggleSaver owns
  trackball = NULL;
  jmState.trackball = NULL;
  active = NULL;
}

const JML_CHAR *JMLibWrapper::possible_styles[] = {
	"Normal",
	"Reverse",
	"Shower",
	"Mills Mess",
	"Center",
	"Windmill"
#ifndef __PALMOS__
	,"Random"
#endif
  ,"JuggleSaver"
};

// Each kind's styles as {type, look}, in the order of their numbers from 1 (jm_set_object_style)
static const int BallStyles[][2] = {{OBJECT_BALL, LOOK_STANDARD}, {OBJECT_BALL, LOOK_BEANBAG}, {OBJECT_BALL, LOOK_STAGE},
                                    {OBJECT_BALL, LOOK_SILICONE}};
static const int ClubStyles[][2] = {{OBJECT_CLUB, LOOK_STANDARD}, {OBJECT_CLUB, LOOK_SLIM}, {OBJECT_FISH, LOOK_STANDARD}};
static const int RingStyles[][2] = {{OBJECT_RING, LOOK_STANDARD}, {OBJECT_RING, LOOK_TWO_TONE}};

// How many styles a kind (OBJECT_BALL, OBJECT_CLUB or OBJECT_RING) has, and them; 0 for no kind
static int StylesOf(int kind, const int (**pStyles)[2]) {
  switch (kind) {
    case OBJECT_BALL: *pStyles = BallStyles; return sizeof BallStyles / sizeof BallStyles[0];
    case OBJECT_CLUB: *pStyles = ClubStyles; return sizeof ClubStyles / sizeof ClubStyles[0];
    case OBJECT_RING: *pStyles = RingStyles; return sizeof RingStyles / sizeof RingStyles[0];
    default: return 0;
  }
}

// The styles a library pattern may give its objects (its objectStyle), as {kind, style}
static const struct { const char* name; int kind, style; } PatternStyles[] = {
    {"beanbag", OBJECT_BALL, 2}, {"stage-ball", OBJECT_BALL, 3}, {"silicone-ball", OBJECT_BALL, 4},
    {"slim-club", OBJECT_CLUB, 2}, {"fish", OBJECT_CLUB, 3}, {"two-tone-ring", OBJECT_RING, 2},
};

void JMLibWrapper::applyObjectStyle(int* pType, int* pLook) {
  *pLook = LOOK_STANDARD;
  const int (*styles)[2];
  int count = StylesOf(*pType, &styles);
  if (count == 0) return;
  int style = objectStyles[*pType];
  if (style == OBJECT_STYLE_RANDOM)
    style = patternStyleKind == *pType ? patternStyle : 1 + randomStyles[*pType] % count;
  *pType = styles[style - 1][0];
  *pLook = styles[style - 1][1];
}

void JMLibWrapper::getObjectTypeEx(object_type_t choice, int i, int* pType, int* pLook) {
  *pLook = LOOK_STANDARD;
  switch (choice) {
    case OBJECT_TYPE_DEFAULT:
      // For JuggleMaster, default means balls, or what a JuggleSaver site gives all its objects
      *pType = i < (int)siteObjectTypes.size() && siteObjectTypes[i] != OBJECT_DEFAULT ? siteObjectTypes[i] : OBJECT_BALL;
      break;
    case OBJECT_TYPE_BALL: *pType = OBJECT_BALL; break;
    case OBJECT_TYPE_CLUB: *pType = OBJECT_CLUB; break;
    case OBJECT_TYPE_RING: *pType = OBJECT_RING; break;
    // a club drawn as a fish, whatever the clubs' style
    case OBJECT_TYPE_FISH: *pType = OBJECT_FISH; return;
    case OBJECT_TYPE_MIXED:
      *pType = (i % 3) + 1;
      break;
    case OBJECT_TYPE_RANDOM:
      // Random: use randomObjectType for consistent randomization
      *pType = randomObjectType < 4 ? randomObjectType : (i % 3) + 1;
      break;
    default:
      *pType = OBJECT_BALL;
      break;
  }
  applyObjectStyle(pType, pLook);
}

int JMLibWrapper::getDecoration() {
  return clubDecoration < DECORATIONS ? clubDecoration : randomDecoration % DECORATIONS;
}

// How far a club's middle is from where the hand holds it, as JuggleSaver draws clubs
#define CLUB_HANDLE 1.0f
// How far below the ball it stands for a club is held, so it sits in the hand rather than on it
#define CLUB_GRIP_DROP 0.125f
// How far behind the objects the juggler stands, so the clubs stick out ahead of the hands
#define JUGGLER_SETBACK 0.3f

// A club or fish held where the ball it stands for is, its middle a handle length along its angle;
// in the air it turns about its middle, which stays as far ahead of the ball as when level
static void PlaceByHandle(ball& b, JML_INT32 next, POS* pPos) {
  b.getClubAngles(&pPos->Elev, &pPos->Rot, next);
  float elev = b.isFlying() ? 0.0f : pPos->Elev * PI / 180.0f, rot = pPos->Rot * PI / 180.0f;
  pPos->x += CLUB_HANDLE * sinf(rot) * cosf(elev);
  pPos->y += CLUB_HANDLE * sinf(elev) - CLUB_GRIP_DROP;
  pPos->z = CLUB_HANDLE * cosf(rot) * cosf(elev);
}

// Transform JuggleMaster coordinates to JuggleSaver coordinates
void JMLibWrapper::doCoordTransform(bool flipY, bool centerOrigin) {
  // unrounded, so throw heights keep their scale whatever size the balls are drawn
  float scalingFactorX = 0.25f / jm->getBallRadiusExact();
  float scalingFactorY = 0.25f / jm->getBallRadiusExact();
  int i = 0;

  // important: JuggleSaver body needs left and right hand swapped
  ball* jmlib_rhand = &(jm->lhand);
  ball* jmlib_lhand = &(jm->rhand);

  if (jmState.UseJMJuggler) {
    //scalingFactorX *= 0.9f;
    //scalingFactorY *= 0.8f;

    jmlib_rhand = &(jm->rhand);
    jmlib_lhand = &(jm->lhand);
  }

  JML_INT32 w = jm->getImageWidth();
  JML_INT32 h = jm->getImageHeight();
  JML_INT32 half_w = centerOrigin ? w / 2 : 0;

  ballRadius = jm->getBallRadius() * scalingFactorX;

  // Balls are thrown from y = 0, as in JuggleSaver, so the juggler stands where JuggleSaver's does
  float yShift = (float)(jm->getBaseline() - 11 - h);

  // left hand
  if (flipY) jmState.leftHand.y = (float)(h - jmlib_lhand->gy);
  else       jmState.leftHand.y = (float)jmlib_lhand->gy;

  jmState.leftHand.y = (jmState.leftHand.y + yShift) * scalingFactorY;
  jmState.leftHand.x = (jmlib_lhand->gx - half_w) * scalingFactorX + ballRadius;

  // right hand
  if (flipY) jmState.rightHand.y = (float)(h - jmlib_rhand->gy);
  else       jmState.rightHand.y = (float)jmlib_rhand->gy;

  jmState.rightHand.y = (jmState.rightHand.y + yShift) * scalingFactorY;
  jmState.rightHand.x = (jmlib_rhand->gx - half_w) * scalingFactorX + ballRadius;

  // balls
  jmState.objectCount = jm->numBalls();
  for(i = jm->numBalls() - 1; i >= 0; i--) {
    if (flipY) jmState.objects[i].y = (float)(h - jm->b[i].gy);
    else       jmState.objects[i].y = (float)jm->b[i].gy;

    jmState.objects[i].y = (jmState.objects[i].y + yShift) * scalingFactorY;
	  jmState.objects[i].x = (jm->b[i].gx - half_w) * scalingFactorX + ballRadius;

    int type, look;
    getObjectTypeEx(objectType, i, &type, &look);
    jmState.objectTypes[i] = type;
    jmState.objectLooks[i] = look;
    jmState.objectDecorations[i] = getDecoration();
    ball& b = jm->b[i];
    switch (type) {
      case OBJECT_CLUB:
      case OBJECT_FISH:
        PlaceByHandle(b, jm->nextThrow(i), &jmState.objects[i]);
        break;
      case OBJECT_RING:
        jmState.objects[i].z = 1.0f;
        jmState.objects[i].Elev = 0.0f;
        jmState.objects[i].Rot = 0.0f;
        break;
      default:
        jmState.objectTypes[i] = OBJECT_BALL;
        jmState.objects[i].z = 0.0f;
        jmState.objects[i].Elev = 0.0f;
        jmState.objects[i].Rot = b.getBallSpin() * 180 / PI;
    }
  }

  // Each flight through the object as placed above, which keeps its offset from the ball it stands for
  jmState.paths = NULL;
  if (GetTrails()) {
    flightPaths.resize(jmState.objectCount);
    JML_FLOAT xs[FLIGHT_SAMPLES], ys[FLIGHT_SAMPLES];
    auto place = [&](JML_FLOAT gx, JML_FLOAT gy, POS* pPos) {
      pPos->x = (gx - half_w) * scalingFactorX + ballRadius;
      pPos->y = ((flipY ? h - gy : gy) + yShift) * scalingFactorY;
    };
    for (i = 0; i < jmState.objectCount; i++) {
      FLIGHT_PATH& path = flightPaths[i];
      path.Points = jm->getFlightPath(i, xs, ys, FLIGHT_SAMPLES, GetTrails() == TRAILS_FULL, &path.Done);
      POS ball;
      place((JML_FLOAT)jm->b[i].gx, (JML_FLOAT)jm->b[i].gy, &ball);
      const POS& drawn = jmState.objects[i];
      for (int k = 0; k < path.Points; k++) {
        place(xs[k], ys[k], &path.At[k]);
        path.At[k].x += drawn.x - ball.x;
        path.At[k].y += drawn.y - ball.y;
        path.At[k].z = drawn.z;
        path.At[k].Rot = path.At[k].Elev = 0.0f;
      }
    }
    jmState.paths = flightPaths.data();
  }

  // What the objects reach over the pattern, as placed above: a club's middle is ahead of the ball it
  // stands for and no higher, dipping below it while the hand carries it
  float top = jm->getBallTop() * scalingFactorY, bottom = jm->getBallBottom() * scalingFactorY;
  FRAMED_BOX& box = jmState.Objects;
  box = {-1e9f, 1e9f, -1e9f, 1e9f};
  for (i = 0; i < jmState.objectCount; i++) {
    int type = jmState.objectTypes[i];
    bool byHandle = type == OBJECT_CLUB || type == OBJECT_FISH;
    float reach = ObjectReach(type, jmState.objectLooks[i]),
          dip = byHandle ? CLUB_GRIP_DROP + CLUB_HANDLE * sinf(-ball::CARRY_DIP * PI / 180.0f) : 0.0f;
    box.Top = max(box.Top, top + reach);
    box.Bottom = min(box.Bottom, bottom - dip - reach);
    box.Near = max(box.Near, (byHandle ? CLUB_HANDLE : jmState.objects[i].z) + reach);
    box.Far = min(box.Far, (byHandle ? 0.0f : jmState.objects[i].z) - reach);
  }

  // body
  struct arm* ap = &jm->ap;

  float z[]   = { 0.0f,  -1.2f, -2.0f, -2.01f, -2.02f, -2.03f };
  //float z[]   = { 0.0f,  -1.2f, -2.0f, -2.0f, -2.0f, -2.0f };
  float rad[] = { 0.15f,  0.2f,  0.3f,  0.3f,  0.3f,  0.3f };

  for(i=0; i<=5; i++) { // arms
    if (flipY) {
      jmState.juggler.ry[i] = (float)(h - ap->ry[i]);
      jmState.juggler.ly[i] = (float)(h - ap->ly[i]);
    }
    else {
      jmState.juggler.ry[i] = (float)ap->ry[i];
      jmState.juggler.ly[i] = (float)ap->ly[i];
    }

    jmState.juggler.ry[i] = (jmState.juggler.ry[i] + yShift) * scalingFactorY;
    jmState.juggler.rx[i] = (ap->rx[i] - half_w) * scalingFactorX;

    jmState.juggler.ly[i] = (jmState.juggler.ly[i] + yShift) * scalingFactorY;
    jmState.juggler.lx[i] = (ap->lx[i] - half_w) * scalingFactorX;

    jmState.juggler.z[i]   = z[i] - JUGGLER_SETBACK;
    jmState.juggler.rad[i] = rad[i];

    // adjust for ball radius
    jmState.juggler.rx[i] -= ballRadius;
    jmState.juggler.ry[i] += ballRadius;
    jmState.juggler.lx[i] += ballRadius;
    jmState.juggler.ly[i] += ballRadius;
  }

  if (flipY) jmState.juggler.hy = (h - ap->hy) * scalingFactorY;
  else       jmState.juggler.hy = ap->hy * scalingFactorY;

  // head
  jmState.juggler.hx = (ap->hx - half_w) * scalingFactorX;
  jmState.juggler.hy = (h - ap->hy);
  jmState.juggler.hy = (jmState.juggler.hy + yShift) * scalingFactorY;
  jmState.juggler.hz = z[5] + 0.1f - JUGGLER_SETBACK;
  jmState.juggler.hr = ap->hr * scalingFactorX;
  jmState.juggler.hy += jmState.juggler.hr/2.0f;

  // extract display list number from JuggleSaver
  jmState.DLStart = js->state.DLStart;
}

engine_t JMLibWrapper::getType() {
 return active->getType();
}

JML_CHAR JMLibWrapper::getHighestThrow(JML_CHAR* site, bool is_sss) {
  JML_INT32 len = (JML_INT32)strlen(site);
  JML_INT32 highest = 0;

  for (int i = 0; i < len; i++) {
    char t = site[i];
    if (is_sss && t == 'x')
      continue;
    else if (t >= '0' && t <= '9')
      t = t - '0';
    else if (t >= 'a' && t <= 'z')
      t = t - 'a' + 10;
    else
      continue;

    if (t > highest)
      highest = t;
  }

  if (highest <= 9)
    return highest + '0';
  else
    return highest - 10 + 'A'; // JuggleSaver uses 0-9, A-Z, a-z
}

// The site validator passes some JuggleSaver-only sites, e.g. "(4c,4c)", that JuggleMaster refuses
static bool juggleMasterAccepts(const JML_CHAR* site) {
  static JMLib* probe = JMLib::alloc_JuggleMaster();
  return probe->setPattern("", site);
}

// Whether setPattern gives the site to JuggleMaster: any siteswap it juggles, unless JuggleSaver
// juggles it with object letters; a siteswap over JML_MAX_SITELEN goes to JuggleMaster, which refuses it
static bool juggleMasterTakes(const JML_CHAR* site) {
  JML_CHAR* s = const_cast<JML_CHAR*>(site);
  bool siteswap = JMSiteValidator::validateVSS(s) || JMSiteValidator::isMSS(s) || JMSiteValidator::isSSS(s);
  bool lettered = JSValidator::hasObjectLetters(site) && JSValidator::validateJSPattern(s);
  return siteswap && !lettered && !JSValidator::hasBounce(site) &&
         (strlen(site) > JML_MAX_SITELEN || juggleMasterAccepts(site));
}

// switches automatically between JuggleMaster and JuggleSaver juggling as needed
// Any valid siteswap is juggled using JuggleMaster.
// Anything else is juggled using JuggleSaver providing that it is a valid pattern
//fixme: extract site for JuggleSaver patterns
void JMLibWrapper::registerRoutineStyles() {
  static bool done = false;
  if (done)
    return;
  done = true;
  JuggleMaster* probe = static_cast<JuggleMaster*>(JMLib::alloc_JuggleMaster());
  for (const JML_CHAR* name : {"Reverse", "Shower", "Mills Mess", "Center", "Windmill"}) {
    probe->setStyle(name);
    JML_INT32 rows;
    const JML_CHAR* data = probe->getStyleData(&rows);
    SetRoutineStyle(name, reinterpret_cast<const signed char*>(data), rows);
  }
  delete probe;
}

void JMLibWrapper::setSmoothChanges(JML_BOOL on) {
  smoothChanges = on;
  js->setSmoothChanges(on);
}

void JMLibWrapper::armChange() {
  if (active == js)
    js->armChange();
}

JML_BOOL JMLibWrapper::setPattern(const JML_CHAR* name, const JML_CHAR* site, JML_FLOAT hr, JML_FLOAT dr) {
  armChange();
  if (site == NULL || !IsRoutine(site)) {
    inRoutine = false;
    return setSite(name, site, hr, dr);
  }
  Routine expanded;
  if (!ExpandRoutine(site, &expanded)) {
    error(const_cast<JML_CHAR*>(expanded.Error.c_str()));
    return false;
  }
  inRoutine = true;
  routine = expanded;
  // the segments' styles, unless another is asked for
  applyStyle();
  if (!setSite(name, routine.Site.c_str(), hr, dr)) {
    inRoutine = false;
    return false;
  }
  delete[] currentPattern;
  currentPattern = new JML_CHAR[strlen(site) + 1];
  strcpy(currentPattern, site);
  return true;
}

JML_BOOL JMLibWrapper::setSite(const JML_CHAR* name, const JML_CHAR* site, JML_FLOAT hr, JML_FLOAT dr) {
  JML_CHAR* expanded = JMSiteValidator::expandShorthand(site);
  if (expanded != NULL) {
    JML_BOOL ok = setSite(name, expanded, hr, dr);
    delete[] expanded;
    return ok;
  }
  siteStyle.clear();
  siteObjectTypes.clear();
  // JuggleMaster takes the default for a ratio out of range
  currentHr = hr < HR_MIN || hr > HR_MAX ? HR_DEF : hr;
  currentDr = dr < DR_MIN || dr > DR_MAX ? DR_DEF : dr;
  SetHeightScale(currentHr / HR_DEF);
  SetDwellScale(currentDr / DR_DEF);

  bool vss = JMSiteValidator::validateVSS(const_cast<JML_CHAR*>(site));
  bool sss = JMSiteValidator::isSSS(const_cast<JML_CHAR*>(site));

  if (!inRoutine && juggleMasterTakes(site)) {
    active = jm;
  }
  // not a valid normal site, may still be a valid JuggleSaver pattern
  else {
    bool js_valid = JSValidator::validateJSPattern(const_cast<JML_CHAR*>(site));

    if (!js_valid) {
      error(const_cast<JML_CHAR*>("Invalid pattern"));
      return false;
    }

    active = js;
  }

  // Recenter the camera for the new pattern, but keep the user's
  // auto-rotate preference (resetCamera forces it on); juggling into it, the camera stays
  if (!js->isChangeArmed() || active != js) {
    JML_BOOL prevSpin = spin;
    resetCamera();
    setAutoRotate(prevSpin);
  }

  if (active->getType() == JUGGLING_ENGINE_JUGGLEMASTER) {
    JML_CHAR high[2];
    high[0] = toupper(getHighestThrow(const_cast<JML_CHAR*>(site), sss));
    high[1] = 0;

    randomObjectType = (rand() % 4) + 1;

    // throws go as high as in JuggleSaver, so the camera frames them the same way
    SetCameraExtraZoom(0);

    // For sites that are incompatible with JuggleSaver set
		// the pattern to be the highest throw in the site
		// this ought to ensure a reasonable camera position
		if (vss) {
      char* site_upper = toupper_strdup(site);
      js->setPattern(site_upper);
      delete[] site_upper;
    }
		else {
      js->setPattern(high);
    }

    jm->setPattern(name, site, hr, dr);
    matchStartHand();
  }
  else { // JuggleSaver
    SetCameraExtraZoom(0);
    js->setPattern(site);

    // A passing or sync site would be a different pattern for JuggleMaster
    if (!inRoutine && JSValidator::isPlainSolo(site)) {
      char* s = GetCurrentSite();
      jm->setPattern(s);
      free(s);
    }

    // Apply object type override for JuggleSaver patterns
    // Note: setPattern() only calls SetPattern() if initialized is true
    // If not initialized, the pattern will be set later during initialization
    captureOriginalObjectTypes();
    applyObjectTypeOverride();
  }

  if (currentPattern != NULL) delete[] currentPattern;
  currentPattern = new JML_CHAR[ strlen(site) + 1];
  strcpy(currentPattern, site);
  if (currentName != NULL) delete[] currentName;
  currentName = new JML_CHAR[strlen(name) + 1];
  strcpy(currentName, name);

	char* cur_site = GetCurrentSite();
	jm_flat->resetJS(cur_site);
	delete[] cur_site;

  // JuggleMaster may still hold another site's own throws
  if (active == jm)
    applyStyle();
  return true;
}

JML_BOOL JMLibWrapper::setStyle(const JML_CHAR* name, JML_UINT8 length, const JML_INT8* data, JML_INT32 offset) {
  if (strcmp(name, "JuggleSaver") == 0)
    return setEngine(JUGGLING_ENGINE_JUGGLESAVER);
  armChange();
  styleName = name;
  styleData.assign(data + offset, data + offset + length * 4);
  applyStyle();
  if (active == js && currentPattern != NULL)
    reloadJuggleSaver();
  return TRUE;
}

JML_BOOL JMLibWrapper::setStyle(const JML_CHAR* name) {
  if (strcmp(name, "JuggleSaver") == 0)
    return setEngine(JUGGLING_ENGINE_JUGGLESAVER);
  armChange();
  styleName = name;
  styleData.clear();
  applyStyle();
  if (active == js && currentPattern != NULL)
    reloadJuggleSaver();
  return TRUE;
}

void JMLibWrapper::applyStyle() {
  if (styleData.empty())
    jm->setStyle(styleName.c_str());
  else
    jm->setStyle(styleName.c_str(), (JML_UINT8) (styleData.size() / 4), styleData.data());

  // JuggleSaver juggles Normal its own way, and JuggleMaster juggles a JuggleSaver site's Normal
  // where the site places its throws
  static const JML_CHAR normal[] = { 13, 0, 4, 0 };
  JML_INT32 rows;
  const JML_CHAR* data = jm->getStyleData(&rows);
  bool isNormal = rows == 1 && memcmp(data, normal, sizeof normal) == 0;
  if (isNormal && inRoutine && !routine.Style.empty())
    SetJugglingStyle(routine.Style.data(), (int) routine.Style.size() / 4);
  else if (isNormal)
    SetJugglingStyle(NULL, 0);
  else
    SetJugglingStyle(reinterpret_cast<const signed char*>(data), rows);
  if (isNormal && active == jm && !siteStyle.empty())
    jm->setStyle(styleName.c_str(), (JML_UINT8) (siteStyle.size() / 4), siteStyle.data());
}

void JMLibWrapper::matchStartHand() {
  // The engines throw the first beat of a sync site with the same hand, and of other sites with
  // opposite hands
  jm->setMirror((!jm->isSync()) != (userMirror != FALSE));
}

void JMLibWrapper::reloadJuggleSaver() {
  SetCameraExtraZoom(0);
  js->setPattern(jugglerSite());
  js->startJuggle();

  captureOriginalObjectTypes();
  applyObjectTypeOverride();
}

// The siteswap JuggleMaster juggles for a JuggleSaver site it does not take as it is, if any (new[])
static JML_CHAR* juggleMasterSiteOf(const JML_CHAR* site) {
  JML_CHAR* plain = JSValidator::juggleMasterSite(site);
  if (plain != NULL && (strlen(plain) > JML_MAX_SITELEN || !juggleMasterTakes(plain))) {
    delete[] plain;
    plain = NULL;
  }
  return plain;
}

JML_BOOL JMLibWrapper::canSwitchEngine() {
  if (currentPattern == NULL || inRoutine || !JSValidator::validateJSPattern(currentPattern))
    return FALSE;
  if (juggleMasterTakes(currentPattern))
    return strlen(currentPattern) <= JML_MAX_SITELEN;
  JML_CHAR* plain = juggleMasterSiteOf(currentPattern);
  signed char rows[255 * 4];
  bool ok = plain != NULL && JugglingStyleOf(currentPattern, rows, 255) > 0;
  delete[] plain;
  return ok;
}

engine_t JMLibWrapper::getPatternEngine() {
  return currentPattern != NULL && !inRoutine && juggleMasterTakes(currentPattern) ? JUGGLING_ENGINE_JUGGLEMASTER
                                                                     : JUGGLING_ENGINE_JUGGLESAVER;
}

JML_BOOL JMLibWrapper::setEngine(engine_t engine) {
  if (active->getType() == engine)
    return TRUE;
  if (currentPattern == NULL)
    return FALSE;

  if (engine == JUGGLING_ENGINE_JUGGLESAVER) {
    if (!JSValidator::validateJSPattern(const_cast<JML_CHAR*>(jugglerSite())))
      return FALSE;
    active = js;
    reloadJuggleSaver();
    return TRUE;
  }

  if (!canSwitchEngine())
    return FALSE;
  std::string name(currentName), site(currentPattern);
  if (juggleMasterTakes(site.c_str())) {
    // setPattern gives the site to JuggleMaster, which takes it
    JML_BOOL ok = setPattern(name.c_str(), site.c_str(), currentHr, currentDr);
    if (ok)
      jm->startJuggle();
    return ok && active == jm;
  }

  // JuggleMaster juggles the plain siteswap, with the site's own throws as its Normal style; the
  // pattern stays the JuggleSaver site
  JML_CHAR* plain = juggleMasterSiteOf(site.c_str());
  signed char rows[255 * 4];
  int count = JugglingStyleOf(site.c_str(), rows, 255);
  JML_BOOL ok = setPattern(name.c_str(), plain, currentHr, currentDr);
  delete[] plain;
  if (!ok || active != jm)
    return FALSE;
  delete[] currentPattern;
  currentPattern = new JML_CHAR[site.size() + 1];
  strcpy(currentPattern, site.c_str());
  siteStyle.assign(rows, rows + count * 4);
  applyStyle();
  jm->startJuggle();
  matchSiteObjectTypes(site.c_str());
  return TRUE;
}

void JMLibWrapper::matchSiteObjectTypes(const JML_CHAR* site) {
  // Each JuggleSaver object keeps the type of the throw it starts with, the same throw as the
  // JuggleMaster ball's first in a site that is not sync
  siteObjectTypes.assign(jm->numBalls(), JSValidator::singleObjectType(site));
  int len;
  PASSING_LAYOUT layout;
  EXT_SITE_INFO* ext = ParsePatternEx(site, &len, &layout);
  if (ext == NULL)
    return;
  if (!jm->isSync() && len > 0) {
    for (int i = 0; i < jm->numBalls(); i++) {
      siteObjectTypes[i] = ext[jm->b[i].firstBeat % len].ObjectType;
    }
  }
  free(ext);
}

JML_CHAR **JMLibWrapper::getStyles(void) {
  return const_cast<JML_CHAR**>(possible_styles);
}

JML_INT32 JMLibWrapper::numStyles(void) {
  return (int)(sizeof(possible_styles)/sizeof(possible_styles[0]));
}

void JMLibWrapper::setPatternDefault(void) {
  jm->setPattern("3 Cascade", "3");
  js->setPattern("3 Cascade", "3b");

  if (currentPattern != NULL) delete[] currentPattern;
  currentPattern = new JML_CHAR[ 2];
  strcpy(currentPattern, "3");
  if (currentName != NULL) delete[] currentName;
  currentName = new JML_CHAR[strlen("3 Cascade") + 1];
  strcpy(currentName, "3 Cascade");
}

void JMLibWrapper::setStyleDefault(void) {
  styleName = "Normal";
  styleData.clear();
  applyStyle();
}

void JMLibWrapper::setHR(JML_FLOAT HR) {
  active->setHR(HR);
}

JML_FLOAT JMLibWrapper::getHR() {
  return active->getHR();
}

void JMLibWrapper::setDR(JML_FLOAT DR) {
  active->setDR(DR);
}

JML_FLOAT JMLibWrapper::getDR() {
  return active->getDR();
}

JML_INT32 JMLibWrapper::numBalls(void) {
  return active->numBalls();
}

JML_INT32 JMLibWrapper::numJugglers(void) {
  return active->numJugglers();
}

JML_BOOL JMLibWrapper::isFeed(void) {
  return active->isFeed();
}

void JMLibWrapper::setFeedWidth(JML_INT32 width) {
  js->setFeedWidth(width);
}

void JMLibWrapper::startJuggle(void) {
  jm->startJuggle();
  js->startJuggle();
}

void JMLibWrapper::stopJuggle(void) {
  jm->stopJuggle();
  js->stopJuggle();
}

void JMLibWrapper::togglePause(void) {
  jm->togglePause();
  js->togglePause();
}

void JMLibWrapper::setPause(JML_BOOL pauseOn) {
  jm->setPause(pauseOn);
  js->setPause(pauseOn);
}

JML_INT32 JMLibWrapper::getStatus(void) {
  return active->getStatus();
}

void JMLibWrapper::updateShownColours() {
  static JML_FLOAT beats[BMAX];
  static JML_INT32 jugglers[BMAX];
  static JML_INT32 hands[BMAX];
  static unsigned rgb[BMAX];
  int mode = GetObjectColouring();
  bool solo = numJugglers() < 2;
  JML_INT32 n = mode == OBJECT_COLOURING_OBJECT ? 0 : active->getShownThrows(beats, jugglers, hands, BMAX);
  // one juggler throws everything: the hand that throws it tells the throws apart
  for (JML_INT32 i = 0; i < n; i++)
    rgb[i] = mode == OBJECT_COLOURING_THROW ? ThrowValueRgb(beats[i])
             : solo                         ? ThrowingHandRgb(hands[i])
                                            : ThrowerRgb(jugglers[i]);
  SetShownColours(rgb, n);
}

void JMLibWrapper::render() {
  if (firstFrame) {
    firstFrame = false;
    active = jm;
    return;
  }

  updateShownColours();

#ifdef GLFONT_SUPPORT
  //renderFont();
#endif

  if (active->getType() == JUGGLING_ENGINE_JUGGLESAVER) {
    if (render_mode == RENDERING_OPENGL_2D) {
      jm_flat->renderJS(js->getState());
    }
		else {
			active->render();
		}
  }
  else {
    if (render_mode == RENDERING_OPENGL_2D) {
      jm_flat->render();
    }
    else {
      doCoordTransform(true, true);
      JMDrawGLScene(&jmState, js->getState());
    }
  }
}

#ifdef GLFONT_SUPPORT
void JMLibWrapper::renderFont() {
  static bool initialized = false;

  if (!initialized) {
    GLuint tex;
    glEnable(GL_TEXTURE_2D);
    glGenTextures(1, &tex);
    int ret =  glFontCreate (&glFont, "times12.glf", tex);

    initialized = true;
  }

  glFontBegin(&glFont);
  glFontTextOut("hello", 0, 0, 0);
  glFontEnd();

/*
//Initialize the viewport
glViewport(0, 0, imageWidth, imageHeight);

//Initialize OpenGL projection matrix
glMatrixMode(GL_PROJECTION);
glLoadIdentity();
glOrtho(0, imageWidth, 0, imageHeight, -1, 1);

//Clear back buffer
glClear(GL_COLOR_BUFFER_BIT);

//Draw some stuff
glMatrixMode(GL_MODELVIEW);
glLoadIdentity();

glFontBegin(&glFont);
glScalef(8.0, 8.0, 8.0);
glTranslatef(30, 30, 0);
glFontTextOut("Test string", 5, 5, 0);
glFontEnd();
glFlush();

//Destroy the font
//glFontDestroy(&font);
*/
}
#endif


//fixme: currently JuggleSaver measures its own delta time, JuggleMaster's is
// measured here. These should be unified into a single timing source.
JML_INT32 JMLibWrapper::doJuggle(void) {
  static float timeDelta = 0;

  js->settleChange(active == js);

  if (active->getType() == JUGGLING_ENGINE_JUGGLESAVER) {
    // JuggleSaver steps by its own measured delta time (fixedFrameRate was
    // forwarded in setFixedFrameRate). Keep the JM clock unarmed so stepping
    // restarts cleanly if the engine switches back.
    haveLastFrameTime = FALSE;
    active->doJuggle();
    return 0;
  }

  float dt;
  if (fixedFrameRate > 0) {
    // Pinned clock: each frame advances exactly 1/fps (deterministic tests)
    dt = 1.0f / fixedFrameRate;
  }
  else {
    struct timeval tvnow;
    unsigned now;

    # ifdef GETTIMEOFDAY_TWO_ARGS
      struct timezone tzp;
      gettimeofday(&tvnow, &tzp);
    # else
      gettimeofday(&tvnow);
    # endif

    now = (unsigned) (tvnow.tv_sec * 1000000 + tvnow.tv_usec);

    if (!haveLastFrameTime) {
      dt = 0.0f;
      haveLastFrameTime = TRUE;
    }
    else {
      dt = (now - lastFrameTime) * 1.0e-6f;
      // Clamp so stalls (background tab, debugger) don't cause catch-up bursts
      if (dt > 0.1f) dt = 0.1f;
    }
    lastFrameTime = now;
  }

  if (jm->getStatus() == ST_JUGGLE) {
    // The speed is beats a second, as in JuggleSaver; doJuggleEx advances one tick of a
    // beat, and the remainder carries over so the animation tracks real time
    timeDelta += JuggleSpeed * dt * jm->ticksPerBeat();
    while (timeDelta >= 1.0f) {
      jm->doJuggleEx();
      timeDelta -= 1.0f;
    }

    jmState.SpinAngle += SpinSpeed * dt;
    jmState.TranslateAngle += TranslateSpeed * dt;
  }

	return 1;
}

JML_BOOL JMLibWrapper::setWindowSize(JML_INT32 width, JML_INT32 height) {
  imageWidth = width;
  imageHeight = height;

  js->setWindowSize(width, height);
  jm_flat->resize(width, height);
	return 1;
}

void JMLibWrapper::setMirror(JML_BOOL mir) {
  userMirror = mir;
  matchStartHand();
  js->setMirror(mir);
}

const JML_CHAR* JMLibWrapper::getSite(void) {
  if (inRoutine && active == js)
    return currentPattern;
  return active->getSite();
}

const RoutinePart* JMLibWrapper::routinePart(int* pBeat) {
  RENDER_STATE* pState = js->getState();
  float time;
  if (pState == NULL || pState->pPattern == NULL || routine.Beats <= 0 || routine.Parts.empty() ||
      !js->targetTime(&time))
    return NULL;
  int beat = (int) floorf(time / pState->pPattern->Jugglers) % routine.Beats;
  if (beat < 0)
    beat += routine.Beats;
  if (pBeat != NULL)
    *pBeat = beat;
  for (const RoutinePart& part : routine.Parts) {
    if (beat >= part.Beat && beat < part.Beat + part.Beats)
      return &part;
  }
  return NULL;
}

const JML_CHAR* JMLibWrapper::getPattName(void) {
  return active->getPattName();
}

const JML_CHAR* JMLibWrapper::getStyle(void) {
  return jm->getStyle();
}

JML_INT32 JMLibWrapper::getImageWidth() {
  return active->getImageWidth();
}

JML_INT32 JMLibWrapper::getImageHeight() {
  return active->getImageHeight();
}

void JMLibWrapper::speedUp(void) {
  if (JuggleSpeed <= 10.0f) JuggleSpeed++;
  js->speedUp();
}

void JMLibWrapper::speedDown(void) {
  if (JuggleSpeed >= 0.1f) JuggleSpeed--;
  js->speedDown();
}

void JMLibWrapper::speedReset(void) {
  JuggleSpeed = JS_SPEED_DEF;
  js->speedReset();
}

void JMLibWrapper::setSpeed(float s) {
  if (s < 0.1) s= 0.1f;
  if (s > 10.0) s = 10.0f;
  JuggleSpeed = s;
  js->setSpeed(s);
}

float JMLibWrapper::speed(void) {
  if (active->getType() == JUGGLING_ENGINE_JUGGLESAVER)
    return js->speed();
  return JuggleSpeed;
}

JML_INT32 JMLibWrapper::getSiteposStart(void) {
  if (inRoutine && active == js) {
    int start, stop;
    return routineThrow(0, &start, &stop) ? start : getPartStart();
  }
  return active->getSiteposStart();
}

JML_INT32 JMLibWrapper::getSiteposStop(void) {
  if (inRoutine && active == js) {
    int start, stop;
    return routineThrow(0, &start, &stop) ? stop : getPartStop();
  }
  return active->getSiteposStop();
}

JML_INT32 JMLibWrapper::getPartStart(void) {
  const RoutinePart* part = inRoutine && active == js ? routinePart() : NULL;
  return part != NULL ? part->TextStart : 0;
}

JML_INT32 JMLibWrapper::getPartStop(void) {
  const RoutinePart* part = inRoutine && active == js ? routinePart() : NULL;
  return part != NULL ? part->TextStop : 0;
}

JML_INT32 JMLibWrapper::getPartThrowStart(JML_INT32 juggler) {
  int start, stop;
  return routineThrow(juggler, &start, &stop) ? start : 0;
}

JML_INT32 JMLibWrapper::getPartThrowStop(JML_INT32 juggler) {
  int start, stop;
  return routineThrow(juggler, &start, &stop) ? stop : 0;
}

bool JMLibWrapper::routineThrow(int juggler, int* pStart, int* pStop) {
  int beat;
  const RoutinePart* part = inRoutine && active == js ? routinePart(&beat) : NULL;
  return part != NULL && PartThrow(*part, beat, juggler, pStart, pStop);
}
JML_INT32 JMLibWrapper::getSiteposLen(void)   { return getSiteposStop() - getSiteposStart(); }
JML_INT32 JMLibWrapper::getBallRadius(void)   { return active->getBallRadius();   }

JML_BOOL JMLibWrapper::isValidPattern(const char* patt) {
	if (IsRoutine(patt)) {
		Routine r;
		return ExpandRoutine(patt, &r);
	}
	JML_CHAR* expanded = JMSiteValidator::expandShorthand(patt);
	char* site = expanded != NULL ? expanded : (char*)patt;
	JML_BOOL ok = JMSiteValidator::validateSite(site) || JSValidator::validateJSPattern(site);
	delete[] expanded;
	return ok;
}

void JMLibWrapper::trackballStart(JML_INT32 x, JML_INT32 y) {
	js->trackballStart(x, y);
}

void JMLibWrapper::trackballTrack(JML_INT32 x, JML_INT32 y) {
	js->trackballTrack(x, y);
}

void JMLibWrapper::trackballMousewheel(JML_INT32 percent, JML_BOOL horizontal) {
	js->trackballMousewheel(percent, horizontal);
}

void JMLibWrapper::orbitCamera(JML_FLOAT deltaNormX, JML_FLOAT deltaNormY) {
    js->orbitCamera(deltaNormX, deltaNormY);
    jmState.SpinAngle = js->state.SpinAngle;
}

void JMLibWrapper::resetCamera() {
	js->resetCamera();
  // Reset JuggleMaster rotation angles to initial state (0.0f)
  jmState.SpinAngle = 0.0f;
  jmState.TranslateAngle = 0.0f;
  // Restore auto-rotate to initial ON state
  spin = TRUE;
  SpinSpeed = SavedSpinSpeed;
  TranslateSpeed = SavedTranslateSpeed;
}

void JMLibWrapper::setCameraAngle(JML_FLOAT spinAngle, JML_FLOAT translateAngle, JML_FLOAT elevation) {
  // Directly set camera rotation angles for both engines
  js->state.SpinAngle = spinAngle;
  js->state.TranslateAngle = translateAngle;
  js->state.orbitElevation = elevation;
  jmState.SpinAngle = spinAngle;
  jmState.TranslateAngle = translateAngle;
  // Reset trackball to avoid conflicts
  gltrackball_reset(js->state.trackball);
  // Keep auto-rotate off
  spin = FALSE;
  SpinSpeed = 0.0f;
  TranslateSpeed = 0.0f;
  js->setAutoRotate(false);
}

void JMLibWrapper::setCameraOffset(JML_FLOAT deltaX, JML_FLOAT deltaY) {
  js->setCameraOffset(deltaX, deltaY);
}

void JMLibWrapper::setCameraCentre(JML_BOOL fixed, JML_FLOAT height) {
  js->setCameraCentre(fixed, height);
}

void JMLibWrapper::zoom(float zoom) {
	js->zoom(zoom);
}

void JMLibWrapper::resetZoom() {
	js->resetZoom();
}

float JMLibWrapper::getZoom() {
	return js->getZoom();
}

void JMLibWrapper::move(float deltaX, float deltaY) {
	js->move(deltaX, deltaY);
}

void JMLibWrapper::toggleAutoRotate() {
  spin = !spin;
  setAutoRotate(spin);
}

void JMLibWrapper::setAutoRotate(JML_BOOL on) {
  spin = on;

  if (on) {
    SpinSpeed = SavedSpinSpeed;
    TranslateSpeed = SavedTranslateSpeed;
  }
  else {
    SpinSpeed = 0.0f;
    TranslateSpeed = 0.0f;
  }

  js->setAutoRotate(on);
}

void JMLibWrapper::setAutoRotate(JML_BOOL on, JML_FLOAT spinSpeed, JML_FLOAT translateSpeed) {
  spin = on;

  if (spinSpeed < 0) spinSpeed = 0.0f;
  if (translateSpeed < 0) translateSpeed = 0.0f;

  SavedSpinSpeed = spinSpeed;
  SavedTranslateSpeed = translateSpeed;

  if (on) {
    SpinSpeed = SavedSpinSpeed;
    TranslateSpeed = SavedTranslateSpeed;
  }
  else {
    SpinSpeed = 0.0f;
    TranslateSpeed = 0.0f;
  }

  js->setAutoRotate(on, spinSpeed, translateSpeed);
}

void JMLibWrapper::setRenderingMode(rendering_t mode) {
  if (mode != render_mode) {
    if (mode == RENDERING_NONE) {

    }
    else if (mode == RENDERING_OPENGL_3D) {
      // reInitialize re-parses the pattern, which re-rolls object types
      js->reInitialize();
      captureOriginalObjectTypes();
      applyObjectTypeOverride();
    }
    else if (mode == RENDERING_OPENGL_2D) {
      jm_flat->initialize(imageWidth, imageHeight);
    }
    else {
      mode = RENDERING_OPENGL_3D;
    }

    render_mode = mode;
  }
}

rendering_t JMLibWrapper::getRenderingMode() { return render_mode; }

void JMLibWrapper::toggleRenderingMode() {
  if (render_mode == RENDERING_OPENGL_3D)
    setRenderingMode(RENDERING_OPENGL_2D);
  else if (render_mode == RENDERING_OPENGL_2D)
    setRenderingMode(RENDERING_OPENGL_3D);
}

void JMLibWrapper::setObjectType(object_type_t type) {
  objectType = type;
  applyObjectTypeOverride();
}

void JMLibWrapper::setObjectStyle(int kind, int style) {
  const int (*styles)[2];
  int count = StylesOf(kind, &styles);
  if (count == 0) return;
  objectStyles[kind] = style >= 1 && style <= count ? style : OBJECT_STYLE_RANDOM;
  if (objectStyles[kind] == OBJECT_STYLE_RANDOM) randomStyles[kind] = rand();
  applyObjectTypeOverride();
}

int JMLibWrapper::getObjectStyle(int kind) {
  return kind >= OBJECT_BALL && kind <= OBJECT_RING ? objectStyles[kind] : OBJECT_STYLE_RANDOM;
}

void JMLibWrapper::newPattern() {
  patternStyleKind = OBJECT_DEFAULT;
  for (int kind = 0; kind < 4; kind++) randomStyles[kind] = rand();
  randomDecoration = rand();
}

void JMLibWrapper::setPatternObjectStyle(const JML_CHAR* style) {
  patternStyleKind = OBJECT_DEFAULT;
  for (const auto& s : PatternStyles)
    if (style != NULL && strcmp(style, s.name) == 0) {
      patternStyleKind = s.kind;
      patternStyle = s.style;
    }
  applyObjectTypeOverride();
}

int JMLibWrapper::getObjectKinds() {
  int kinds = 0, type, look;
#ifdef JUGGLESAVER_SUPPORT
  RENDER_STATE* pState = js->getState();
  if (active == js && pState != NULL && pState->pPattern != NULL) {
    for (int i = 0; i < pState->pPattern->Objects; i++) {
      type = pState->pPattern->pObjectInfo[i].ObjectType;
      kinds |= 1 << (type == OBJECT_FISH ? OBJECT_CLUB : type);
    }
    return kinds;
  }
#endif
  for (int i = 0; i < jm->numBalls(); i++) {
    getObjectTypeEx(objectType, i, &type, &look);
    kinds |= 1 << (type == OBJECT_FISH ? OBJECT_CLUB : type);
  }
  return kinds;
}

object_type_t JMLibWrapper::getObjectType() {
  return objectType;
}

void JMLibWrapper::setClubDecoration(int decoration) {
  clubDecoration = decoration >= 0 && decoration <= DECORATIONS ? decoration : DECORATION_STANDARD;
  randomDecoration = rand();
  applyObjectTypeOverride();
}

int JMLibWrapper::getClubDecoration() {
  return clubDecoration;
}

void JMLibWrapper::captureOriginalObjectTypes() {
#ifdef JUGGLESAVER_SUPPORT
  originalObjectTypes.clear();
  originalObjectLooks.clear();
  RENDER_STATE* pState = js->getState();
  if (pState == NULL || pState->pPattern == NULL) return;
  PATTERN_INFO* pPattern = pState->pPattern;
  // A site JuggleMaster takes has no object letters: balls, as JuggleMaster juggles it, and so are a
  // routine's objects when none of its segments names them
  bool balls = getPatternEngine() == JUGGLING_ENGINE_JUGGLEMASTER ||
               (inRoutine && !JSValidator::hasObjectLetters(jugglerSite()));
  for (int i = 0; i < pPattern->Objects; i++) {
    originalObjectTypes.push_back(balls ? OBJECT_BALL : pPattern->pObjectInfo[i].ObjectType);
    originalObjectLooks.push_back(pPattern->pObjectInfo[i].Look);
  }
#endif
}

void JMLibWrapper::applyObjectTypeOverride() {
#ifdef JUGGLESAVER_SUPPORT
  // Only apply override for JuggleSaver patterns
  if (active->getType() != JUGGLING_ENGINE_JUGGLESAVER) {
    return;
  }

  // Get JuggleSaver pattern state
  RENDER_STATE* pState = js->getState();
  if (pState == NULL || pState->pPattern == NULL) {
    return;
  }

  PATTERN_INFO* pPattern = pState->pPattern;
  for (int i = 0; i < pPattern->Objects; i++) {
    OBJECT_POSITION* pObj = &pPattern->pObjectInfo[i];
    pObj->Decoration = getDecoration();
    // DEFAULT restores the pattern-parsed types from the snapshot; any other choice sets every object,
    // whatever the site gave it; either way in its kind's style
    if (objectType != OBJECT_TYPE_DEFAULT)
      getObjectTypeEx(objectType, i, &pObj->ObjectType, &pObj->Look);
    else if ((int)originalObjectTypes.size() == pPattern->Objects) {
      pObj->ObjectType = originalObjectTypes[i];
      applyObjectStyle(&pObj->ObjectType, &pObj->Look);
    }
  }
#endif // JUGGLESAVER_SUPPORT
}

#endif // JUGGLESAVER_SUPPORT
