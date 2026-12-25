#include "muse/attacks.hpp"
#include "muse/rules.hpp"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <initializer_list>
#include <string>
namespace {
using namespace muse;
void check(bool ok,const std::string& msg){if(!ok){std::cerr<<"FAIL: "<<msg<<'\n';std::exit(EXIT_FAILURE);}}
Bitboard sq(std::initializer_list<Square> xs){Bitboard b=0;for(auto s:xs)b|=square_bb(s);return b;}
Position fen(const std::string& f){Position p;check(parse_fen(f,p),"parse "+f);check(is_position_legal(p),"consistent "+f);return p;}
void expect(const Position& p,Square s,Bitboard b,const char* msg){check(attacks_from(p,s)==b,msg);}
void fixed_tests(){
 {auto p=fen("7k/8/5p2/8/3P4/8/8/K7 w - - 0 1");expect(p,27,sq({34,36}),"white pawn");expect(p,45,sq({36,38}),"black pawn");}
 {auto p=fen("7k/8/8/8/3N4/8/8/K7 w - - 0 1");expect(p,27,sq({17,33,10,42,12,44,21,37}),"knight center");}
 {auto p=fen("7k/8/8/8/N7/8/8/7K w - - 0 1");expect(p,24,sq({9,41,18,34}),"knight edge");}
 {auto p=fen("7k/8/3P4/8/1p1R4/8/8/K7 w - - 0 1");expect(p,27,sq({35,43,19,11,3,26,25,28,29,30,31}),"rook blockers");}
 {auto p=fen("7k/6p1/8/8/3B4/8/1P6/K7 w - - 0 1");expect(p,27,sq({36,45,54,34,41,48,20,13,6,18,9}),"bishop rays");}
 {auto p=fen("8/7k/8/8/3Q4/8/8/K7 w - - 0 1");check(std::popcount(attacks_from(p,27))==27,"queen center");}
 {auto p=fen("7k/8/8/8/3K4/8/8/8 w - - 0 1");check(std::popcount(attacks_from(p,27))==8,"king center");}
 {auto p=fen("7k/8/8/8/K7/8/8/8 w - - 0 1");expect(p,24,sq({16,17,25,32,33}),"king edge");}
}
void aggregation_tests(){
 auto p=fen("7k/8/8/8/3p4/8/1B6/3R3K w - - 0 1");
 auto m=generate_attack_map(p);
 check(m.attackers(Color::white,27)==2,"two attackers on d4");
 check(m.is_attacked(Color::white,27),"d4 attacked");
 Bitboard type_union=0;for(auto b:m.by_piece_type[0])type_union|=b;
 check(type_union==m.by_color[0],"color union");
 auto pinned=fen("4r3/8/k7/8/8/8/4R3/4K3 w - - 0 1");
 auto a=attacks_from(pinned,12);
 check((a&square_bb(11))&&(a&square_bb(13)),"pinned rook attacks sideways geometrically");
}
void invariants_and_random(){
 auto p=fen("r3k2r/ppp2ppp/2n1bn2/3pp3/3PP3/2N1BN2/PPP2PPP/R3K2R w KQkq - 0 1");
 auto verify=[](const Position& q){
  auto m=generate_attack_map(q);
  for(Color c:{Color::white,Color::black}){
   const auto ci=static_cast<std::size_t>(c);Bitboard u=0;
   for(auto b:m.by_piece_type[ci])u|=b;
   check(u==m.by_color[ci],"by_color union");
   for(Square s=0;s<64;++s){
    check(m.is_attacked(c,s)==(m.attackers(c,s)>0),"count boolean");
    check(m.is_attacked(c,s)==is_square_attacked(q,s,c),"reference differential");
    std::uint8_t count=0;
    for(std::size_t t=0;t<6;++t){Bitboard bb=q.pieces[ci][t];while(bb){
     Square from=static_cast<Square>(std::countr_zero(bb));bb&=bb-1;
     if(attacks_from(q,from)&square_bb(s))++count;
    }}
    check(m.attackers(c,s)==count,"attacker multiplicity");
   }
  }
 };
 verify(p);
 std::uint64_t rng=0xD1B54A32D192ED03ULL;
 for(int i=0;i<1200;++i){
  verify(p);
  auto moves=generate_legal_moves(p);
  if(moves.empty()){p=starting_position();continue;}
  rng^=rng<<7;rng^=rng>>9;rng^=rng<<8;
  UndoState u;check(make_move(p,moves[static_cast<std::size_t>(rng%moves.size())],u),"random legal move");
 }
}
void invalid_queries(){
 auto p=starting_position();
 check(attacks_from(p,no_square)==0,"no_square attacks zero");
 check(attacks_from(p,32)==0,"empty square attacks zero");
 auto m=generate_attack_map(p);
 check(m.attackers(Color::white,no_square)==0&&!m.is_attacked(Color::black,no_square),"invalid map query");
}
}
int main(){fixed_tests();aggregation_tests();invalid_queries();invariants_and_random();std::cout<<"Attack generation tests passed.\n";return EXIT_SUCCESS;}
