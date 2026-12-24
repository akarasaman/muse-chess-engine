#include "muse/rules.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
void check(bool v,const char* s){if(!v){std::cerr<<"FAIL: "<<s<<'\n';std::exit(1);}}
int main(){
    auto p=muse::starting_position();
    check(muse::perft(p,1)==20,"initial perft 1");
    check(muse::perft(p,2)==400,"initial perft 2");
    check(muse::perft(p,3)==8902,"initial perft 3");
    auto original=p;
    auto moves=muse::generate_legal_moves(p);
    check(moves.size()==20,"initial legal move count");
    muse::UndoState u; check(muse::make_move(p,moves.front(),u),"make move");
    muse::unmake_move(p,u); check(p==original,"make/unmake restores full state");
    check(muse::to_fen(p)=="rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1","starting FEN serialization");
    muse::Position parsed; check(muse::parse_fen(muse::to_fen(p),parsed),"FEN parse"); check(parsed==p,"FEN round trip");
    std::cout<<"Rules smoke tests passed\n";
}
