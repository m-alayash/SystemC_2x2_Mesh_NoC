#include <systemc>
#include <array>
#include <deque>
#include <vector>
#include <random>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <cstdint>
#include <string>
#include <algorithm>
#include <cstdlib>
using namespace sc_core;
constexpr int N=4, PORTS=5, DEPTH=4;
enum Port {LOCAL=0,NORTH=1,EAST=2,SOUTH=3,WEST=4};
struct Packet {int id,src,dst,born,hops; uint32_t payload;};
struct Router {std::array<std::deque<Packet>,PORTS> input; std::array<int,PORTS> rr{};};
int neighbor(int r,int port) {int x=r%2,y=r/2; if(port==NORTH&&y>0)return r-2; if(port==SOUTH&&y<1)return r+2; if(port==EAST&&x<1)return r+1; if(port==WEST&&x>0)return r-1; return -1;}
int opposite(int p) {if(p==NORTH)return SOUTH; if(p==SOUTH)return NORTH; if(p==EAST)return WEST; if(p==WEST)return EAST; return LOCAL;}
int route(int r,int dst) {int x=r%2,y=r/2,dx=dst%2,dy=dst/2; if(x<dx)return EAST; if(x>dx)return WEST; if(y<dy)return SOUTH; if(y>dy)return NORTH; return LOCAL;}
uint32_t payload_for(int id,int src,int dst) {return 0xA5A50000u^(uint32_t(id)*2654435761u)^(uint32_t(src)<<8)^uint32_t(dst);}
struct Config {double rate; bool hotspot; int active_cycles; int max_drain; uint32_t seed; std::string csv;};
SC_MODULE(NoC) {
 sc_clock clk{"clk",sc_time(10,SC_NS)};
 std::array<Router,N> routers;
 Config cfg;
 std::mt19937 rng;
 std::uniform_real_distribution<double> probability{0.0,1.0};
 int cycle=0,next_id=0,injected=0,delivered=0,rejected=0,stalled=0,max_latency=0;
 long long latency_sum=0,hop_sum=0,occupied_sum=0;
 std::vector<Packet> originals;
 std::vector<bool> seen;
 struct Move {int from,in,to,out; Packet packet;};
 SC_HAS_PROCESS(NoC);
 NoC(sc_module_name name,Config c):sc_module(name),cfg(c),rng(c.seed) {SC_THREAD(run);}
 int choose_destination(int src) {if(cfg.hotspot&&src!=3)return 3; std::uniform_int_distribution<int> pick(0,N-2); int v=pick(rng); return v>=src?v+1:v;}
 void inject(int src,int dst) {
   if(src==dst||dst<0||dst>=N)throw std::runtime_error("invalid destination");
   auto &q=routers[src].input[LOCAL];
   if((int)q.size()>=DEPTH){++rejected;return;}
   Packet p{next_id++,src,dst,cycle,0,0}; p.payload=payload_for(p.id,p.src,p.dst);
   originals.push_back(p);seen.push_back(false);q.push_back(p);++injected;
 }
 int queued() const {int count=0;for(const auto&r:routers)for(const auto&q:r.input)count+=(int)q.size();return count;}
 void tick() {
   // Snapshot occupancy; all decisions use pre-edge state.
   int occupancy[N][PORTS]{};
   for(int r=0;r<N;++r)for(int p=0;p<PORTS;++p)occupancy[r][p]=(int)routers[r].input[p].size();
   bool used_input[N][PORTS]{};
   bool reserved_destination[N][PORTS]{};
   std::vector<Move> moves;
   for(int r=0;r<N;++r)for(int out=0;out<PORTS;++out){
     int to=(out==LOCAL)?r:neighbor(r,out);
     if(to<0)continue;
     int dstport=(out==LOCAL)?LOCAL:opposite(out);
     if(out!=LOCAL && (occupancy[to][dstport]>=DEPTH||reserved_destination[to][dstport])){
       // Count only actual blocked requests, not idle output ports.
       for(int in=0;in<PORTS;++in)if(occupancy[r][in]&&!used_input[r][in]&&route(r,routers[r].input[in].front().dst)==out){++stalled;break;}
       continue;
     }
     int chosen=-1;
     for(int k=0;k<PORTS;++k){int in=(routers[r].rr[out]+k)%PORTS;
       if(used_input[r][in]||!occupancy[r][in])continue;
       if(route(r,routers[r].input[in].front().dst)==out){chosen=in;break;}
     }
     if(chosen<0)continue;
     moves.push_back({r,chosen,to,out,routers[r].input[chosen].front()});
     used_input[r][chosen]=true;
     if(out!=LOCAL)reserved_destination[to][dstport]=true;
     routers[r].rr[out]=(chosen+1)%PORTS;
   }
   for(const auto&m:moves)routers[m.from].input[m.in].pop_front();
   for(const auto&m:moves){Packet p=m.packet;
     if(m.out==LOCAL){
       if(p.dst!=m.to||p.id<0||p.id>=(int)seen.size()||seen[p.id])throw std::runtime_error("duplicate or misrouted packet");
       const auto &ref=originals[p.id];
       if(p.src!=ref.src||p.dst!=ref.dst||p.born!=ref.born||p.payload!=ref.payload||p.payload!=payload_for(p.id,p.src,p.dst))throw std::runtime_error("packet corruption");
       seen[p.id]=true;++delivered;int latency=cycle-p.born+1;
       latency_sum+=latency;hop_sum+=p.hops;max_latency=std::max(max_latency,latency);
     }else{++p.hops;auto&q=routers[m.to].input[opposite(m.out)];
       if((int)q.size()>=DEPTH)throw std::runtime_error("FIFO overflow");
       q.push_back(p);
     }
   }
   for(const auto&r:routers)for(const auto&q:r.input)if((int)q.size()>DEPTH)throw std::runtime_error("FIFO capacity violated");
   occupied_sum+=queued();++cycle;
 }
 void run(){
   for(int i=0;i<cfg.active_cycles;++i){wait(clk.posedge_event());
     for(int src=0;src<N;++src)if(probability(rng)<cfg.rate)inject(src,choose_destination(src));
     tick();
   }
   int drain=0;
   while(queued()>0&&drain<cfg.max_drain){wait(clk.posedge_event());tick();++drain;}
   if(queued()!=0||delivered!=injected)throw std::runtime_error("undelivered packets after drain");
   for(bool v:seen)if(!v)throw std::runtime_error("missing packet ID");
   std::cout<<std::fixed<<std::setprecision(3);
   double avg=delivered?double(latency_sum)/delivered:0.0;
   double throughput=double(delivered)/cycle;
   std::cout<<"pattern="<<(cfg.hotspot?"hotspot":"uniform")<<" rate="<<cfg.rate
            <<" injected="<<injected<<" delivered="<<delivered<<" rejected="<<rejected
            <<" stalls="<<stalled<<" avg_latency="<<avg<<" max_latency="<<max_latency
            <<" throughput="<<throughput<<" cycles="<<cycle<<" drain="<<drain<<" PASS\n";
   std::ofstream f(cfg.csv,std::ios::app);
   if(!f)throw std::runtime_error("cannot open results CSV");
   f<<std::fixed<<std::setprecision(6)
    <<(cfg.hotspot?"hotspot":"uniform")<<','<<cfg.rate<<','<<cfg.seed<<','<<cfg.active_cycles<<','<<cycle<<','
    <<injected<<','<<delivered<<','<<rejected<<','<<stalled<<','<<avg<<','<<max_latency<<','<<throughput<<','
    <<(delivered?double(hop_sum)/delivered:0.0)<<','<<double(occupied_sum)/cycle<<'\n';
   sc_stop();
 }
};
int sc_main(int argc,char*argv[]){
 if(argc!=7){std::cerr<<"Usage: noc <uniform|hotspot> <rate> <active_cycles> <max_drain> <seed> <csv>\n";return 2;}
 try{
  std::string pattern=argv[1];if(pattern!="uniform"&&pattern!="hotspot")throw std::runtime_error("invalid pattern");
  Config cfg{std::stod(argv[2]),pattern=="hotspot",std::stoi(argv[3]),std::stoi(argv[4]),(uint32_t)std::stoul(argv[5]),argv[6]};
  if(cfg.rate<0||cfg.rate>1||cfg.active_cycles<=0||cfg.max_drain<=0)throw std::runtime_error("invalid simulation parameters");
  NoC noc{"noc",cfg};sc_start();return 0;
 }catch(const std::exception&e){std::cerr<<"ERROR: "<<e.what()<<'\n';return 1;}
}
