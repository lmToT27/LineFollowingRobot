// Closed-loop regression plant. Sensor values come from an actual 18 mm track,
// not hand-authored LineReading sequences. Motor lag/deadband are assumptions,
// swept explicitly; this is not a substitute for measurements on the robot.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../Follower.cpp"
#include "../Drive.cpp"
#include "../LineSensors.cpp"

int testPwm[32] = {}, testAdc[32] = {};
uint32_t testMillis, testMicros;
struct Point { double x, y; };

double segmentDistance(Point q, Point a, Point b) {
  const double dx=b.x-a.x, dy=b.y-a.y;
  const double t=std::max(0.0,std::min(1.0,((q.x-a.x)*dx+(q.y-a.y)*dy)/(dx*dx+dy*dy)));
  return std::hypot(q.x-a.x-t*dx,q.y-a.y-t*dy);
}
double trackDistance(Point q,const std::vector<Point>& path) {
  double distance=1e9;
  for (size_t i=1;i<path.size();++i)
    distance=std::min(distance,segmentDistance(q,path[i-1],path[i]));
  return distance;
}
std::vector<Point> makeTrack(double radius,int side,double angleDegrees=90) {
  std::vector<Point> p={{-800,0},{0,0}};
  if (radius>0) for(int i=1;i<=int(angleDegrees);++i) {
    const double angle=i*3.141592653589793/180;
    p.push_back({radius*std::sin(angle),side*radius*(1-std::cos(angle))});
  }
  const double a=angleDegrees*3.141592653589793/180;
  p.push_back({radius*std::sin(a)+1000*std::cos(a),
               side*(radius*(1-std::cos(a))+1000*std::sin(a))});
  return p;
}
double wheelSpeed(int pwm,double deadband) {
  if (std::abs(pwm)<=deadband) return 0;
  return std::copysign(515.0*(std::abs(pwm)-deadband)/(65.0-deadband),double(pwm));
}

struct Result { bool finish; int misses, recoveries, advances; double rms, x,y; int wrongFirstPivot; };
Result run(double radius,int side,double tau,double deadband,double bias=0,bool disturbed=false,double angleDegrees=90,bool sBend=false,bool trace=false) {
  auto path=makeTrack(radius,side,angleDegrees);
  double a=side*angleDegrees*3.141592653589793/180;
  Point exit={radius*std::sin(std::abs(a)),side*radius*(1-std::cos(a))};
  if(sBend) {
    path=makeTrack(radius,side,90);
    path.pop_back();
    path.push_back({radius,side*(radius+170)});
    for(int i=1;i<=90;++i) {
      const double theta=i*3.141592653589793/180;
      path.push_back({radius+radius*(1-std::cos(theta)),side*(radius+170+radius*std::sin(theta))});
    }
    exit={2*radius,side*(2*radius+170)};
    a=0;
    path.push_back({exit.x+1000,exit.y});
  }
  resetFollower(); beginDrive(); setDriveEnabled(true);
  for(int i=0;i<SENSOR_COUNT;++i) {
    minimum[i]=100; maximum[i]=3000; inverseSpan[i]=1.0f/2900;
  }
  double x=-400,y=disturbed ? side*5.0 : 0,heading=disturbed ? side*0.015 : 0,vl=0,vr=0,sumError=0;
  uint32_t random=12345;
  int misses=0, samples=0,recoveries=0,advances=0;
  int wrongFirstPivot=0;
  bool firstPivotSeen=false;
  const double dt=CONTROL_PERIOD_US*1e-6;
  const char* previous="WAIT";
  for(uint32_t step=1;step<=uint32_t(8.0/dt);++step) {
    const WheelCommand applied=appliedDrive();
    const double alpha=dt/(tau+dt);
    vl+=alpha*(wheelSpeed(applied.left,deadband)*(1+bias)-vl);
    vr+=alpha*(wheelSpeed(applied.right,deadband)*(1-bias)-vr);
    const double yaw=(vl-vr)/WHEEL_TRACK_MM;
    const double speed=(vl+vr)*0.5;
    heading+=yaw*dt;
    x+=speed*std::cos(heading)*dt; y+=speed*std::sin(heading)*dt;
    for(int i=0;i<SENSOR_COUNT;++i) {
      const double offset=(i-(SENSOR_COUNT-1)*0.5)*SENSOR_PITCH_MM;
      const Point sensor={x+SENSOR_LOOKAHEAD_MM*std::cos(heading)-offset*std::sin(heading),
                          y+SENSOR_LOOKAHEAD_MM*std::sin(heading)+offset*std::cos(heading)};
      const double distance=trackDistance(sensor,path);
      const double strength=1.0/(1+std::exp((distance-LINE_WIDTH_MM*0.5)/1.2));
      random=random*1664525U+1013904223U;
      const int noise=disturbed ? int((random>>16)%61)-30 : 0;
      testAdc[SENSOR_PINS[i]]=100+int(2900*strength)+noise;
    }
    const LineReading line=readLine();
    if(line.peak<LINE_PEAK) ++misses;
    else { sumError+=std::pow(line.position*SENSOR_MM_PER_POSITION,2); ++samples; }
    const auto command=updateFollower(line,step*CONTROL_PERIOD_US,estimateDriveTravelMm(CONTROL_PERIOD_US));
    applyDrive(command,CONTROL_PERIOD_US);
    const auto diagnostic=followerDiagnostic();
    if(trace && ((diagnostic.mode!=previous) || (x>-200 && step%10==0 && step<800)))
      fprintf(stderr,"t=%.3f xy=%.1f,%.1f h=%.1f mode=%s e=%.1f width=%d edge=%d%d cmd=%d,%d\n",
        step*dt,x,y,heading*180/3.141592653589793,diagnostic.mode,line.position*SENSOR_MM_PER_POSITION,
        line.last-line.first+1,int(line.outerLeft),int(line.outerRight),command.left,command.right);
    if(diagnostic.mode!=previous) {
      if(std::string(diagnostic.mode)=="RECOVER") { ++recoveries; firstPivotSeen=false; }
      if(std::string(diagnostic.mode)=="ADVANCE") ++advances;
      previous=diagnostic.mode;
    }
    if(!firstPivotSeen && std::string(diagnostic.mode)=="RECOVER" && line.peak<LINE_PEAK &&
       command.left*command.right<0 && std::abs(command.left+command.right)<=2) {
      firstPivotSeen=true;
      if((command.left-command.right)*side<0) ++wrongFirstPivot;
    }
    const double progress=(x-exit.x)*std::cos(a)+(y-exit.y)*std::sin(a);
    const double lateral=-(x-exit.x)*std::sin(a)+(y-exit.y)*std::cos(a);
    if(progress>400 && std::abs(lateral)<60 && std::cos(heading-a)>0.95)
      return {true,misses,recoveries,advances,std::sqrt(sumError/std::max(samples,1)),x,y,wrongFirstPivot};
  }
  return {false,misses,recoveries,advances,std::sqrt(sumError/std::max(samples,1)),x,y,wrongFirstPivot};
}

int main(int argc,char** argv) {
  if(argc>1 && std::string(argv[1])=="--acute-trace") {
    const auto r=run(0,1,0.02,20,0,false,135,false,true);
    return r.finish?0:1;
  }
  const bool stress=argc>1 && (std::string(argv[1])=="--stress" || std::string(argv[1])=="--s-stress" || std::string(argv[1])=="--extended-stress");
  const bool extended=argc>1 && (std::string(argv[1])=="--extended" || std::string(argv[1])=="--extended-stress");
  const bool sBend=argc>1 && (std::string(argv[1])=="--s-bend" || std::string(argv[1])=="--s-stress");
  int passed=0,total=0;
  int totalMisses=0, totalRecoveries=0,totalAdvances=0;
  int totalWrongFirstPivot=0;
  puts("angle_deg,radius_mm,side,lag_ms,deadband,bias,finish,missing_ms,recoveries,advances,rms_mm,final_x,final_y");
  for(double angle:extended?std::vector<double>{45,90,135,144,180}:std::vector<double>{90})
    for(double radius:sBend?std::vector<double>{100,150,250}:std::vector<double>{0,100,150,250,400})
    for(int side:{-1,1}) for(double tau:stress?std::vector<double>{0.02,0.06,0.12}:std::vector<double>{0.02,0.06})
      for(double deadband:stress?std::vector<double>{0,20,35}:std::vector<double>{20})
        for(double bias:stress?std::vector<double>{-0.03,0,0.03}:std::vector<double>{0}) {
      // A zero-radius 180-degree "bend" retraces the same incoming segment;
      // it is a dead end without an observable separate outgoing line.
      if(radius==0 && angle==180) continue;
      const Result r=run(radius,side,tau,deadband,bias,stress,angle,sBend);
      ++total; if(r.finish) ++passed;
      totalMisses+=r.misses; totalRecoveries+=r.recoveries; totalAdvances+=r.advances;
      totalWrongFirstPivot+=r.wrongFirstPivot;
      if(!stress || !r.finish) printf("%.0f,%.0f,%d,%.0f,%.0f,%.2f,%d,%.0f,%d,%d,%.2f,%.1f,%.1f\n",angle,radius,side,tau*1000,deadband,bias,
             int(r.finish),r.misses*CONTROL_PERIOD_US/1000.0,r.recoveries,r.advances,r.rms,r.x,r.y);
    }
  printf("# Track simulation: %d/%d completed (assumed plants).\n",passed,total);
  printf("# Total missing %.0f ms; recovery entries %d; blind advances %d.\n",
          totalMisses*CONTROL_PERIOD_US/1000.0,totalRecoveries,totalAdvances);
  printf("# First search pivots opposite the reference bend: %d.\n",totalWrongFirstPivot);
  return passed==total?0:1;
}
