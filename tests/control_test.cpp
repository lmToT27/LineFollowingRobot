#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../Follower.cpp"
#include "../Drive.cpp"

int testPwm[32] = {};
LineReading reading(float position) { return {position,1,3,4,1,false,false}; }
const LineReading lost={0,0,-1,-1,0,false,false};
WheelCommand sample(LineReading line,uint32_t now) { return updateFollower(line,now,0); }
bool modeIs(const char *name) { return strcmp(followerDiagnostic().mode,name)==0; }
void bounded(WheelCommand c) { assert(abs(c.left)<=MAX_PWM && abs(c.right)<=MAX_PWM); }

void straightSimulation(float y,float heading) {
  resetFollower(); WheelCommand c{};
  const float dt=CONTROL_PERIOD_US*1e-6f;
  for(uint32_t i=1;i<=2000;++i) {
    const float vl=c.left*kinematics::speedPerPwm(),vr=c.right*kinematics::speedPerPwm();
    heading+=(vl-vr)/WHEEL_TRACK_MM*dt;
    y+=(vl+vr)*0.5f*sinf(heading)*dt;
    const float error=-(y+SENSOR_LOOKAHEAD_MM*sinf(heading))/cosf(heading);
    assert(fabsf(error)<SENSOR_PITCH_MM*(SENSOR_COUNT-1)*0.5f);
    c=sample(reading(error/SENSOR_MM_PER_POSITION),i*CONTROL_PERIOD_US);
    bounded(c);
  }
  assert(fabsf(y)<=STEERING_DEADBAND_MM+0.2f && fabsf(heading)<0.02f);
}

int main() {
  resetFollower();
  WheelCommand c=sample(lost,2000);
  assert(c.left==0 && c.right==0 && modeIs("WAIT"));
  c=sample(reading(0),4000);
  assert(c.left==STRAIGHT_PWM && c.right==STRAIGHT_PWM);

  // The same visible stripe must always drive from its measured position,
  // even when it is wide/oblique. No default junction direction or blind move.
  for(int side:{-1,1}) for(int width:{2,4,5}) {
    resetFollower();
    LineReading curve={side*0.4f,1,side<0?0:SENSOR_COUNT-width,
                       side<0?width-1:SENSOR_COUNT-1,1,side<0,side>0};
    for(uint32_t now=2000;now<500000;now+=CONTROL_PERIOD_US) {
      c=sample(curve,now);
      assert(modeIs("FOLLOW"));
      assert((c.left-c.right)*side>0);
      assert(max(c.left,c.right)<=STRAIGHT_PWM);
      assert(followerDiagnostic().cornerTravelMm==0);
      bounded(c);
    }
  }

  // A clear line on the right cannot command a left turn from a D transient.
  resetFollower(); sample(reading(0.65f),2000);
  for(uint32_t now=4000;now<40000;now+=CONTROL_PERIOD_US) {
    c=sample(reading(0.30f),now);
    assert(c.left>=c.right);
  }
  notifyFollowerPaused();
  c=sample(reading(0.3f),100000);
  assert(followerDiagnostic().derivative==0);
  assert(isfinite(followerDiagnostic().rateMmS));
  resetFollower(); sample(reading(0),UINT32_MAX-1000U);
  bounded(sample(reading(0.2f),999U));
  assert(isfinite(followerDiagnostic().derivative));

  resetFollower(); sample(reading(0),2000);
  for(uint32_t i=2;i<100;++i) {
    c=sample(reading(i%2?0.005f:-0.005f),i*CONTROL_PERIOD_US);
    assert(c.left==c.right);
  }
  const LineReading bar={0,1,0,7,1,true,true};
  c=sample(bar,202000);
  assert(c.left==CORNER_PWM && c.right==CORNER_PWM && modeIs("FOLLOW"));

  // Brief dropouts, including another loss immediately after reacquiring.
  resetFollower(); uint32_t now=2000; sample(reading(0),now);
  for(int cycle=0;cycle<3;++cycle) {
    for(int i=0;i<LINE_LOSS_CONFIRM_SAMPLES;++i) { now+=CONTROL_PERIOD_US; sample(lost,now); }
    now+=60000; sample(lost,now);
    assert(modeIs("RECOVER"));
    for(uint32_t t=0;t<=LINE_REACQUIRE_CONFIRM_US;t+=CONTROL_PERIOD_US) {
      now+=CONTROL_PERIOD_US; c=sample(reading(0),now);
    }
    assert(modeIs("FOLLOW") && c.left==CORNER_PWM && c.right==CORNER_PWM);
  }

  // Recovery first follows the actual observed side, then at most one sweep
  // the other way. Glimpses cannot keep searching indefinitely.
  for(int side:{-1,1}) {
    resetFollower(); now=2000;
    sample(reading(side*0.6f),now);
    for(int i=0;i<LINE_LOSS_CONFIRM_SAMPLES;++i) { now+=CONTROL_PERIOD_US; sample(lost,now); }
    const uint32_t started=now;
    c=sample(lost,started+LINE_LOSS_HOLD_US);
    assert(c.left*side>0 && c.right*side<0);
    c=sample(lost,started+LINE_LOSS_HOLD_US+LINE_RECOVERY_FIRST_SWEEP_US);
    assert(c.left*side<0 && c.right*side>0);
    for(uint32_t t=LINE_LOSS_HOLD_US+LINE_RECOVERY_FIRST_SWEEP_US+CONTROL_PERIOD_US;
        t<=LINE_RECOVERY_TIMEOUT_US;t+=CONTROL_PERIOD_US) {
      c=sample(t%40000==0?reading(0):lost,started+t);
      bounded(c);
    }
    assert(modeIs("FAULT") && c.left==0 && c.right==0);
    now=started+LINE_RECOVERY_TIMEOUT_US+CONTROL_PERIOD_US;
    for(uint32_t t=0;t<STOPPED_LINE_RESUME_US;t+=CONTROL_PERIOD_US) {
      c=sample(reading(0),now+t);
      assert(c.left==0 && c.right==0);
    }
    c=sample(reading(0),now+STOPPED_LINE_RESUME_US);
    assert(modeIs("FOLLOW") && c.left==CORNER_PWM && c.right==CORNER_PWM);
  }

  // A central selected cluster can coexist with a separate edge mark. Position
  // zero must not be interpreted as "left" and overwrite the observed side.
  for(int side:{-1,1}) {
    resetFollower(); sample(reading(0),2000);
    LineReading hint={0,1,3,4,2,side<0,side>0};
    sample(hint,4000);
    sample(reading(0),6000);
    uint32_t hintNow=6000;
    for(int i=0;i<LINE_LOSS_CONFIRM_SAMPLES;++i) { hintNow+=CONTROL_PERIOD_US; sample(lost,hintNow); }
    c=sample(lost,hintNow+LINE_LOSS_HOLD_US);
    assert(c.left*side>0 && c.right*side<0);
  }

  // Confirmed one-sided previews brake before the selected central position
  // moves, then turn immediately on loss without reversing a confident side.
  for(int side:{-1,1}) {
    resetFollower(); sample(reading(0),2000);
    LineReading hint={0,1,3,4,2,side<0,side>0};
    c=sample(hint,4000);
    assert(c.left==CORNER_PWM && c.right==CORNER_PWM);
    c=sample(hint,6000);
    assert(c.left==CORNER_PWM && c.right==CORNER_PWM);
    uint32_t hintNow=6000;
    for(int i=0;i<LINE_LOSS_CONFIRM_SAMPLES;++i) { hintNow+=CONTROL_PERIOD_US; c=sample(lost,hintNow); }
    assert(modeIs("RECOVER") && c.left*side>0 && c.right*side<0);
    c=sample(lost,hintNow+LINE_LOSS_HOLD_US+LINE_RECOVERY_FIRST_SWEEP_US);
    assert(c.left*side>0 && c.right*side<0);
    c=sample(lost,hintNow+SHARP_RECOVERY_TIMEOUT_US);
    assert(modeIs("FAULT") && c.left==0 && c.right==0);
  }

  // A real new opposite-side stripe overrides a stale preview immediately.
  resetFollower(); sample(reading(0),2000);
  LineReading rightHint={0,1,3,4,2,false,true};
  sample(rightHint,4000); sample(rightHint,6000);
  c=sample(reading(-0.4f),8000);
  assert(c.left<c.right);
  uint32_t changedNow=8000;
  for(int i=0;i<LINE_LOSS_CONFIRM_SAMPLES;++i) { changedNow+=CONTROL_PERIOD_US; sample(lost,changedNow); }
  c=sample(lost,changedNow+LINE_LOSS_HOLD_US);
  assert(c.left<0 && c.right>0);

  // A line caught just before the search deadline gets its finite 12 ms
  // confirmation instead of faulting halfway through the reacquisition.
  resetFollower(); sample(reading(0),2000);
  uint32_t lateNow=2000;
  for(int i=0;i<LINE_LOSS_CONFIRM_SAMPLES;++i) { lateNow+=CONTROL_PERIOD_US; sample(lost,lateNow); }
  const uint32_t lateStarted=lateNow;
  lateNow=lateStarted+LINE_RECOVERY_TIMEOUT_US-6000;
  for(uint32_t t=0;t<=LINE_REACQUIRE_CONFIRM_US;t+=CONTROL_PERIOD_US) {
    c=sample(reading(0),lateNow+t);
    assert(!modeIs("FAULT"));
  }
  assert(modeIs("FOLLOW") && c.left==CORNER_PWM && c.right==CORNER_PWM);

  // User regression: after a left marker, a weak opposite centroid can persist
  // before loss. It is neither strong opposite evidence nor a centered straight.
  // Expiring the marker at 150 ms used to select the rightward default.
  resetFollower(); sample(reading(0),2000);
  LineReading leftHint={0,1,3,4,2,true,false};
  sample(leftHint,4000); sample(leftHint,6000);
  for(uint32_t t=8000;t<206000;t+=CONTROL_PERIOD_US) sample(reading(0.05f),t);
  c=sample(lost,206000);
  c=sample(lost,208000);
  c=sample(lost,210000);
  assert(modeIs("RECOVER") && c.left<0 && c.right>0);

  // A genuine centered straight continuation clears that old junction hint;
  // a later unrelated gap gets the normal wait, not an immediate corner pivot.
  resetFollower(); sample(reading(0),2000);
  sample(leftHint,4000); sample(leftHint,6000);
  uint32_t clearNow=6000;
  for(uint32_t t=0;t<=EDGE_PREVIEW_CLEAR_STRAIGHT_US;t+=CONTROL_PERIOD_US) {
    clearNow+=CONTROL_PERIOD_US; sample(reading(0),clearNow);
  }
  clearNow+=LINE_SIDE_MEMORY_US;
  sample(reading(0),clearNow);
  for(int i=0;i<LINE_LOSS_CONFIRM_SAMPLES;++i) { clearNow+=CONTROL_PERIOD_US; c=sample(lost,clearNow); }
  assert(modeIs("RECOVER") && c.left>=0 && c.right>=0);

  // A tiny opposite-side error immediately after reacquisition must not erase
  // a still-fresh strong turn observation and flip the next recovery sweep.
  resetFollower(); sample(reading(0.4f),2000);
  uint32_t relossNow=2000;
  for(int i=0;i<LINE_LOSS_CONFIRM_SAMPLES;++i) { relossNow+=CONTROL_PERIOD_US; sample(lost,relossNow); }
  for(uint32_t t=0;t<=LINE_REACQUIRE_CONFIRM_US;t+=CONTROL_PERIOD_US) {
    relossNow+=CONTROL_PERIOD_US; sample(reading(-0.05f),relossNow);
  }
  assert(modeIs("FOLLOW"));
  for(int i=0;i<LINE_LOSS_CONFIRM_SAMPLES;++i) { relossNow+=CONTROL_PERIOD_US; sample(lost,relossNow); }
  c=sample(lost,relossNow+LINE_LOSS_HOLD_US);
  assert(c.left>0 && c.right<0);

  straightSimulation(8,0.02f); straightSimulation(-8,-0.02f);

  beginDrive(); setDriveEnabled(true);
  applyDrive({MAX_PWM,MAX_PWM},CONTROL_PERIOD_US);
  assert(appliedDrive().left==PWM_ACCEL_STEP);
  applyDrive({MAX_PWM,MAX_PWM},CONTROL_PERIOD_US*2);
  assert(appliedDrive().left==PWM_ACCEL_STEP*3);
  applyDrive({1,1},CONTROL_PERIOD_US);
  assert(appliedDrive().left==PWM_ACCEL_STEP*3-PWM_BRAKE_STEP);
  applyDrive({-MAX_PWM,-MAX_PWM},CONTROL_PERIOD_US);
  assert(appliedDrive().left==0);
  applyDrive({-MAX_PWM,-MAX_PWM},CONTROL_PERIOD_US);
  assert(appliedDrive().left==-PWM_ACCEL_STEP);
  applyDrive({0,0},CONTROL_PERIOD_US);
  assert(appliedDrive().left==0 && appliedDrive().right==0);
  setDriveEnabled(false);
  applyDrive({MAX_PWM,MAX_PWM},CONTROL_PERIOD_US);
  assert(appliedDrive().left==0 && estimateDriveTravelMm(CONTROL_PERIOD_US)==0);

  if(fabsf(SPEED_AT_CALIBRATION_MM_S-515)<0.01f && SPEED_CALIBRATION_PWM==65) {
    setDriveEnabled(true); float distance=0;
    for(uint32_t t=0;t<OFFLINE_TEST_MS*1000;t+=CONTROL_PERIOD_US) {
      distance+=estimateDriveTravelMm(CONTROL_PERIOD_US);
      applyDrive({OFFLINE_TEST_PWM,OFFLINE_TEST_PWM},CONTROL_PERIOD_US);
    }
    assert(fabsf(distance-SPEED_CALIBRATION_DISTANCE_MM)<SPEED_CALIBRATION_DISTANCE_MM*0.01f);
    setDriveEnabled(false);
  }
  puts("Direct PD, direction, recovery, timing and drive tests passed.");
}
