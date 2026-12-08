// Included from remote_players.hpp inside namespace cst.
// Buffer received poses; never interpolate across identity/map/model changes.
struct TimedPose { Pose pose; double time; };
struct Track {
    std::deque<TimedPose> samples;
    mutable double playhead=-1, last_render=-1;
    double interval=.10, jitter=.03, delay=.22;
};
class Players {
    std::map<unsigned,Track> tracks;
    double received=-1;
    static Pose interpolate(const Pose& a,const Pose& b,float k) {
        Pose p=k>=.5f?b:a;
        p.x=a.x+(b.x-a.x)*k;p.y=a.y+(b.y-a.y)*k;p.z=a.z+(b.z-a.z)*k;
        p.yaw=std::remainder(a.yaw+angle_delta(a.yaw,b.yaw)*k,6.28318530718f);
        return p;
    }
    static Pose sample(const Track& t,double now) {
        // One monotonic, arrival-time playback clock. Never let the clock
        // run past the newest observation while the network is stalled.
        const auto& q=t.samples;
        const double goal=std::clamp(now-t.delay,q.front().time,q.back().time);
        if(t.playhead<0){
            t.playhead=goal;t.last_render=now;
        }else if(now>=t.last_render){
            const double dt=now-t.last_render;
            // Delay reductions and resumed delivery may require catch-up,
            // but must not jump the playhead. Repeated reads at the same
            // timestamp do not advance it. No speculative extrapolation.
            t.playhead=std::max(q.front().time,
                std::max(t.playhead,std::min(goal,t.playhead+1.25*dt)));
            t.last_render=now;
        }
        const double at=t.playhead;
        if(at<=q.front().time)return q.front().pose;
        for(size_t i=1;i<q.size();++i)if(at<=q[i].time){
            const auto& a=q[i-1];const auto& b=q[i];
            const auto dt=b.time-a.time;
            const auto k=dt>0?float(std::clamp((at-a.time)/dt,0.,1.)):1.f;
            return interpolate(a.pose,b.pose,k);
        }
        // Under a prolonged outage freeze at the newest known location,
        // rather than predicting movement through walls.
        return q.back().pose;
    }
    static bool continuous(const Pose& a,const Pose& b) {
        if(a.name!=b.name||a.level!=b.level||a.outfit!=b.outfit)return false;
        const float dx=a.x-b.x,dy=a.y-b.y,dz=a.z-b.z;
        return dx*dx+dy*dy+dz*dz<=100.f;
    }
public:
    void clear(){tracks.clear();received=-1;}
    void update(const std::vector<Pose>& ps,unsigned self,double now){
        if(!std::isfinite(now)||(received>=0&&now<received))return;
        if(received>=0&&now-received>1.5)clear();
        std::map<unsigned,Track> next;
        for(const auto& p:ps){
            if(p.id==self)continue;
            Track t;
            auto it=tracks.find(p.id);
            if(it!=tracks.end()&&!it->second.samples.empty()&&continuous(it->second.samples.back().pose,p)){
                t=std::move(it->second);
                auto gap=now-t.samples.back().time;
                if(gap>0){
                    const double error=std::abs(gap-t.interval);
                    t.interval+=.20*(gap-t.interval);
                    t.jitter+=.20*(error-t.jitter);
                    const double target=std::clamp(t.interval*1.35+t.jitter*2.0,.14,.65);
                    // Increase quickly enough to catch bursty RPCs, reduce
                    // slowly to avoid speeding up noticeably after a pause.
                    t.delay+=std::clamp(target-t.delay,-.008,.04);
                }else if(gap==0)t.samples.pop_back();
            }
            t.samples.push_back({p,now});
            // Retain the active interpolation bracket unless the hard
            // memory limit requires eviction.
            while(t.samples.size()>64||(t.samples.size()>2&&
                now-t.samples[1].time>1.4&&t.samples[1].time<=t.playhead))
                t.samples.pop_front();
            next.emplace(p.id,std::move(t));
        }
        tracks=std::move(next);received=now;
    }
    std::vector<Pose> visible(const std::string& level,double now) const{
        std::vector<Pose> result;
        if(!std::isfinite(now)||received<0||now-received>1.5)return result;
        for(const auto& kv:tracks)if(kv.second.samples.back().pose.level==level)
            result.push_back(sample(kv.second,now));
        return result;
    }
};
