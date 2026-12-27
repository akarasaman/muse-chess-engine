#include "muse/f5_position_corpus.hpp"
#include "muse/rules.hpp"
#include <array>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>
namespace {
std::string identity(const std::string& fen) {
    muse::Position p{};
    if (!muse::parse_fen(fen,p) || !muse::is_position_legal(p))
        throw std::runtime_error("invalid FEN in comparison corpus");
    std::istringstream in(muse::to_fen(p));
    std::string board,side,castle,ep;
    in>>board>>side>>castle>>ep;
    return board+" "+side+" "+castle+" "+ep;
}
std::vector<std::string> read_f4_fens(const std::string& path) {
    std::ifstream in(path);
    if(!in) throw std::runtime_error("cannot open F4 corpus: "+path);
    std::string line; std::getline(in,line);
    std::vector<std::string> fens;
    while(std::getline(in,line)) {
        const auto tab=line.rfind('\t');
        if(tab==std::string::npos) throw std::runtime_error("malformed F4 TSV row");
        fens.push_back(line.substr(tab+1));
    }
    return fens;
}
}
int main(int argc,char**argv) {
    if(argc!=3) {
        std::cerr<<"Usage: muse-f5-corpus <f4-corpus.tsv> <f5-output.tsv>\n";
        return 2;
    }
    try {
        const auto f4=read_f4_fens(argv[1]);
        std::unordered_set<std::string> old;
        for(const auto& fen:f4) old.insert(identity(fen));
        const auto entries=muse::generate_f5_position_corpus();
        std::ofstream out(argv[2],std::ios::trunc);
        if(!out) throw std::runtime_error("cannot create F5 TSV");
        out<<"split\tid\tcategory\tphase\tseed\tgame_index\tply\tside_to_move\tin_check\tmaterial\tfen\n";
        std::array<std::array<std::size_t,2>,3> sides{};
        for(const auto&e:entries) {
            if(old.contains(identity(e.fen)))
                throw std::runtime_error("F5 root overlaps F4: "+e.id);
            const std::size_t c=e.category=="in_check"?0:e.category=="capture_rich"?1:2;
            const std::size_t side=e.side_to_move=="white"?0:1;
            ++sides[c][side];
            out<<e.split<<'\t'<<e.id<<'\t'<<e.category<<'\t'<<e.phase<<'\t'
               <<e.seed<<'\t'<<e.game_index<<'\t'<<e.ply<<'\t'<<e.side_to_move<<'\t'
               <<(e.in_check?"true":"false")<<'\t'<<e.material<<'\t'<<e.fen<<'\n';
        }
        out.close();
        if(!out) throw std::runtime_error("failed writing F5 TSV");
        std::cout<<"f5_positions="<<entries.size()<<"\nf4_positions="<<f4.size()
                 <<"\nf4_overlap=0\nmaster_seed=20261229\ngame_count=128\nmax_plies=220\n";
        for(std::size_t i=0;i<3;++i)
            std::cout<<"category_"<<i<<"_white="<<sides[i][0]
                     <<"\ncategory_"<<i<<"_black="<<sides[i][1]<<'\n';
        std::cout<<"output="<<argv[2]<<'\n';
        return 0;
    } catch(const std::exception&e) {
        std::cerr<<"F5 corpus generation failed: "<<e.what()<<'\n'; return 1;
    }
}