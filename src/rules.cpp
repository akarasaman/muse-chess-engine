#include "muse/rules.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <cctype>
#include <sstream>
#include <limits>

namespace muse {
namespace {
constexpr int idx(Color c) { return static_cast<int>(c); }
constexpr int idx(PieceType p) { return static_cast<int>(p); }
Piece make_piece(Color c, PieceType p) {
    return static_cast<Piece>(1 + idx(c)*6 + idx(p));
}
Color piece_color(Piece p) { return static_cast<int>(p) <= 6 ? Color::white : Color::black; }
PieceType piece_type(Piece p) { return static_cast<PieceType>((static_cast<int>(p)-1)%6); }
bool inside(int f,int r) { return f>=0 && f<8 && r>=0 && r<8; }
void add_move(std::vector<Move>& m,int from,int to) {
    Move x{}; x.from=static_cast<Square>(from); x.to=static_cast<Square>(to); m.push_back(x);
}
void add_pawn_move(std::vector<Move>& m,int from,int to,bool promotion) {
    if (!promotion) { add_move(m,from,to); return; }
    for (PieceType p : {PieceType::queen,PieceType::rook,PieceType::bishop,PieceType::knight}) {
        Move x{}; x.from=static_cast<Square>(from); x.to=static_cast<Square>(to);
        x.is_promotion=true; x.promotion=p; m.push_back(x);
    }
}
char piece_char(Piece p) {
    if (p==Piece::none) return ' ';
    constexpr char chars[]=" PNBRQK";
    char c=chars[static_cast<int>(piece_type(p))+1];
    return piece_color(p)==Color::white ? c : static_cast<char>(std::tolower(c));
}
}
Piece piece_at(const Position& p,Square s) noexcept {
    if (s>=64) return Piece::none;
    for (int c=0;c<2;++c) for (int t=0;t<6;++t)
        if (p.pieces[c][t] & square_bb(s)) return make_piece(static_cast<Color>(c),static_cast<PieceType>(t));
    return Piece::none;
}
bool is_square_attacked(const Position& p,Square target,Color by) noexcept {
    if (target>=64) return false;
    const int tf=file_of(target), tr=rank_of(target);
    const int pawn_source_rank=tr+(by==Color::white?-1:1);
    for (int df : {-1,1}) if (inside(tf+df,pawn_source_rank)) {
        Square s=static_cast<Square>((pawn_source_rank)*8+tf+df);
        if (piece_at(p,s)==make_piece(by,PieceType::pawn)) return true;
    }
    constexpr int knight[8][2]={{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
    for (auto& d:knight) if(inside(tf+d[0],tr+d[1]) &&
        piece_at(p,static_cast<Square>((tr+d[1])*8+tf+d[0]))==make_piece(by,PieceType::knight)) return true;
    constexpr int dirs[8][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
    for(int i=0;i<8;++i) for(int n=1;n<8;++n) {
        int f=tf+dirs[i][0]*n,r=tr+dirs[i][1]*n;
        if(!inside(f,r)) break;
        Piece q=piece_at(p,static_cast<Square>(r*8+f));
        if(q==Piece::none) continue;
        if(piece_color(q)==by) {
            PieceType t=piece_type(q);
            if(n==1 && t==PieceType::king) return true;
            if(t==PieceType::queen || (i<4 && t==PieceType::rook) || (i>=4 && t==PieceType::bishop)) return true;
        }
        break;
    }
    return false;
}
bool in_check(const Position& p,Color c) noexcept {
    Bitboard king=p.pieces[idx(c)][idx(PieceType::king)];
    if(!king) return true;
    Square s=static_cast<Square>(std::countr_zero(king));
    return is_square_attacked(p,s,opposite(c));
}
std::vector<Move> generate_pseudo_legal_moves(const Position& p) {
    std::vector<Move> out; Color us=p.side_to_move, them=opposite(us);
    for(int from=0;from<64;++from) {
        Piece q=piece_at(p,static_cast<Square>(from)); if(q==Piece::none || piece_color(q)!=us) continue;
        PieceType t=piece_type(q); int f=from%8,r=from/8;
        if(t==PieceType::pawn) {
            int step=us==Color::white?1:-1, last=us==Color::white?7:0;
            int nr=r+step;
            if(inside(f,nr) && piece_at(p,static_cast<Square>(nr*8+f))==Piece::none) {
                add_pawn_move(out,from,nr*8+f,nr==last);
                int start=us==Color::white?1:6, nnr=r+2*step;
                if(r==start && piece_at(p,static_cast<Square>(nnr*8+f))==Piece::none) add_move(out,from,nnr*8+f);
            }
            for(int df:{-1,1}) if(inside(f+df,nr)) {
                int to=nr*8+f+df; Piece dst=piece_at(p,static_cast<Square>(to));
                if(dst!=Piece::none && piece_color(dst)==them && piece_type(dst)!=PieceType::king) {
                    add_pawn_move(out,from,to,nr==last);
                } else if(dst==Piece::none && p.en_passant_square==to) {
                    const int captured_square=to+(us==Color::white?-8:8);
                    if(piece_at(p,static_cast<Square>(captured_square))==make_piece(them,PieceType::pawn)) {
                        const std::size_t before=out.size();
                        add_pawn_move(out,from,to,nr==last);
                        for(std::size_t k=before;k<out.size();++k) out[k].is_en_passant=true;
                    }
                }
            }
        } else {
            constexpr int knight[8][2]={{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
            constexpr int dirs[8][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
            if(t==PieceType::knight || t==PieceType::king) {
                for(auto& d:knight) if(t==PieceType::knight && inside(f+d[0],r+d[1])) {
                    int to=(r+d[1])*8+f+d[0]; Piece dst=piece_at(p,static_cast<Square>(to));
                    if(dst==Piece::none || (piece_color(dst)==them && piece_type(dst)!=PieceType::king)) add_move(out,from,to);
                }
                for(auto& d:dirs) if((t==PieceType::king || t==PieceType::queen || (t==PieceType::bishop && d[0]!=0 && d[1]!=0) || (t==PieceType::rook && (d[0]==0 || d[1]==0)))) {
                    int max=t==PieceType::king?1:7;
                    for(int n=1;n<=max;++n) { int nf=f+d[0]*n,nr=r+d[1]*n; if(!inside(nf,nr)) break;
                        int to=nr*8+nf; Piece dst=piece_at(p,static_cast<Square>(to));
                        if(dst==Piece::none) add_move(out,from,to);
                        else { if(piece_color(dst)==them && piece_type(dst)!=PieceType::king) add_move(out,from,to); break; }
                    }
                }
            } else {
                for(int i=0;i<8;++i) if((t==PieceType::queen)||(t==PieceType::bishop && i>=4)||(t==PieceType::rook && i<4)) {
                    for(int n=1;n<8;++n) { int nf=f+dirs[i][0]*n,nr=r+dirs[i][1]*n; if(!inside(nf,nr)) break;
                        int to=nr*8+nf; Piece dst=piece_at(p,static_cast<Square>(to));
                        if(dst==Piece::none) add_move(out,from,to);
                        else { if(piece_color(dst)==them && piece_type(dst)!=PieceType::king) add_move(out,from,to); break; }
                    }
                }
            }
        }
    }
    // Castling candidates; attacked-square and path checks are applied in make/legal filtering.
    int home=us==Color::white?4:60;
    if(piece_at(p,static_cast<Square>(home))==make_piece(us,PieceType::king) && !in_check(p,us)) {
        bool ks=us==Color::white?p.castling.white_king_side:p.castling.black_king_side;
        bool qs=us==Color::white?p.castling.white_queen_side:p.castling.black_queen_side;
        if(ks && piece_at(p,static_cast<Square>(home+1))==Piece::none && piece_at(p,static_cast<Square>(home+2))==Piece::none &&
           piece_at(p,static_cast<Square>(home+3))==make_piece(us,PieceType::rook) &&
           !is_square_attacked(p,static_cast<Square>(home+1),them) && !is_square_attacked(p,static_cast<Square>(home+2),them)) {
            Move m{};m.from=static_cast<Square>(home);m.to=static_cast<Square>(home+2);m.is_castling=true;out.push_back(m);
        }
        if(qs && piece_at(p,static_cast<Square>(home-1))==Piece::none && piece_at(p,static_cast<Square>(home-2))==Piece::none &&
           piece_at(p,static_cast<Square>(home-3))==Piece::none &&
           piece_at(p,static_cast<Square>(home-4))==make_piece(us,PieceType::rook) &&
           !is_square_attacked(p,static_cast<Square>(home-1),them) && !is_square_attacked(p,static_cast<Square>(home-2),them)) {
            Move m{};m.from=static_cast<Square>(home);m.to=static_cast<Square>(home-2);m.is_castling=true;out.push_back(m);
        }
    }
    return out;
}
bool make_move(Position& p,const Move& m,UndoState& undo) {
    if(m.from>=64 || m.to>=64) return false;
    Piece moving=piece_at(p,m.from); if(moving==Piece::none || piece_color(moving)!=p.side_to_move) return false;
    undo.previous=p; Color us=p.side_to_move; PieceType type=piece_type(moving);
    Piece captured=piece_at(p,m.to);
    if(m.is_en_passant) { int cs=static_cast<int>(m.to)+(us==Color::white?-8:8); captured=piece_at(p,static_cast<Square>(cs)); p.pieces[idx(opposite(us))][idx(PieceType::pawn)] &= ~square_bb(static_cast<Square>(cs)); }
    if(captured!=Piece::none) p.pieces[idx(piece_color(captured))][idx(piece_type(captured))] &= ~square_bb(m.to);
    p.pieces[idx(us)][idx(type)] &= ~square_bb(m.from);
    PieceType placed=m.is_promotion?m.promotion:type;
    p.pieces[idx(us)][idx(placed)] |= square_bb(m.to);
    if(m.is_castling) {
        int rook_from=m.to>m.from?m.from+3:m.from-4, rook_to=m.to>m.from?m.from+1:m.from-1;
        p.pieces[idx(us)][idx(PieceType::rook)] &= ~square_bb(static_cast<Square>(rook_from));
        p.pieces[idx(us)][idx(PieceType::rook)] |= square_bb(static_cast<Square>(rook_to));
    }
    if(type==PieceType::king) {
        if(us==Color::white) p.castling.white_king_side=p.castling.white_queen_side=false;
        else p.castling.black_king_side=p.castling.black_queen_side=false;
    }
    auto clear_rook_right=[&](Square s) {
        if(s==0) p.castling.white_queen_side=false;
        if(s==7) p.castling.white_king_side=false;
        if(s==56) p.castling.black_queen_side=false;
        if(s==63) p.castling.black_king_side=false;
    };
    if(type==PieceType::rook) clear_rook_right(m.from);
    if(captured!=Piece::none && piece_type(captured)==PieceType::rook) clear_rook_right(m.to);
    p.en_passant_square=no_square;
    if(type==PieceType::pawn && std::abs(static_cast<int>(m.to)-static_cast<int>(m.from))==16)
        p.en_passant_square=static_cast<Square>((static_cast<int>(m.from)+static_cast<int>(m.to))/2);
    if (type==PieceType::pawn || captured!=Piece::none) {
        p.halfmove_clock=0;
    } else if (p.halfmove_clock<std::numeric_limits<std::uint16_t>::max()) {
        ++p.halfmove_clock;
    }
    if(us==Color::black && p.fullmove_number<std::numeric_limits<std::uint16_t>::max()) {
        ++p.fullmove_number;
    }
    p.side_to_move=opposite(us);
    return true;
}
void unmake_move(Position& p,const UndoState& u) noexcept { p=u.previous; }

bool is_position_legal(const Position& p) noexcept {
    // Consistency check only; this does not prove historical reachability.
    if (std::popcount(p.pieces[idx(Color::white)][idx(PieceType::king)]) != 1 ||
        std::popcount(p.pieces[idx(Color::black)][idx(PieceType::king)]) != 1) return false;

    Bitboard occupied = 0;
    for (const auto& by_color : p.pieces) {
        for (Bitboard bb : by_color) {
            if ((occupied & bb) != 0) return false;
            occupied |= bb;
        }
    }

    // The side to move may be in check; the side that just moved may not.
    return !in_check(p, opposite(p.side_to_move));
}
std::vector<Move> generate_legal_moves(Position& p) {
    auto pseudo=generate_pseudo_legal_moves(p); std::vector<Move> legal; legal.reserve(pseudo.size()); Color us=p.side_to_move;
    for(const Move& m:pseudo) { UndoState u; if(!make_move(p,m,u)) continue; bool ok=!in_check(p,us); unmake_move(p,u); if(ok) legal.push_back(m); }
    return legal;
}
std::uint64_t perft(Position& p,int depth) {
    if(depth<=0) return 1;
    auto moves=generate_legal_moves(p); std::uint64_t nodes=0;
    for(const Move& m:moves) {
        UndoState u;
        if(!make_move(p,m,u)) continue;
        nodes+=perft(p,depth-1);
        unmake_move(p,u);
    }
    return nodes;
}
bool parse_fen(const std::string& fen,Position& p) {
    std::istringstream in(fen); std::string board,side,castle,ep; unsigned half=0,full=1;
    if(!(in>>board>>side>>castle>>ep>>half>>full)) return false;
    std::string extra;
    if(in>>extra) return false;
    Position q{}; int rank=7,file=0;
    for(char c:board) {
        if(c=='/') { if(file!=8 || rank==0)return false; --rank;file=0;continue; }
        if(c>='1'&&c<='8') { file+=c-'0'; if(file>8)return false; continue; }
        char lo=static_cast<char>(std::tolower(c)); PieceType t;
        switch(lo){case 'p':t=PieceType::pawn;break;case 'n':t=PieceType::knight;break;case 'b':t=PieceType::bishop;break;case 'r':t=PieceType::rook;break;case 'q':t=PieceType::queen;break;case 'k':t=PieceType::king;break;default:return false;}
        if(file>=8||rank<0)return false;
        Color col=std::isupper(static_cast<unsigned char>(c))?Color::white:Color::black;
        q.pieces[idx(col)][idx(t)] |= square_bb(static_cast<Square>(rank*8+file)); ++file;
    }
    if(rank!=0||file!=8)return false;
    if(side=="w")q.side_to_move=Color::white;else if(side=="b")q.side_to_move=Color::black;else return false;
    if(castle!="-") for(char c:castle) {
        switch(c) {
            case 'K': if(q.castling.white_king_side)return false; q.castling.white_king_side=true; break;
            case 'Q': if(q.castling.white_queen_side)return false; q.castling.white_queen_side=true; break;
            case 'k': if(q.castling.black_king_side)return false; q.castling.black_king_side=true; break;
            case 'q': if(q.castling.black_queen_side)return false; q.castling.black_queen_side=true; break;
            default:return false;
        }
    }
    if(ep!="-") {
        if(ep.size()!=2||ep[0]<'a'||ep[0]>'h'||ep[1]<'1'||ep[1]>'8')return false;
        q.en_passant_square=static_cast<Square>((ep[1]-'1')*8+ep[0]-'a');
    }
    if(full==0||half>65535||full>65535)return false;
    q.halfmove_clock=static_cast<std::uint16_t>(half);q.fullmove_number=static_cast<std::uint16_t>(full);
    const Bitboard back_ranks=0xFF000000000000FFULL;
    if((q.pieces[0][idx(PieceType::pawn)]|q.pieces[1][idx(PieceType::pawn)])&back_ranks)return false;
    if(std::popcount(q.pieces[0][idx(PieceType::king)])!=1||std::popcount(q.pieces[1][idx(PieceType::king)])!=1)return false;
    const Square wk=static_cast<Square>(std::countr_zero(q.pieces[0][idx(PieceType::king)]));
    const Square bk=static_cast<Square>(std::countr_zero(q.pieces[1][idx(PieceType::king)]));
    if(std::abs(file_of(wk)-file_of(bk))<=1 && std::abs(rank_of(wk)-rank_of(bk))<=1)return false;
    if(q.castling.white_king_side && (piece_at(q,4)!=make_piece(Color::white,PieceType::king)||piece_at(q,7)!=make_piece(Color::white,PieceType::rook)))return false;
    if(q.castling.white_queen_side && (piece_at(q,4)!=make_piece(Color::white,PieceType::king)||piece_at(q,0)!=make_piece(Color::white,PieceType::rook)))return false;
    if(q.castling.black_king_side && (piece_at(q,60)!=make_piece(Color::black,PieceType::king)||piece_at(q,63)!=make_piece(Color::black,PieceType::rook)))return false;
    if(q.castling.black_queen_side && (piece_at(q,60)!=make_piece(Color::black,PieceType::king)||piece_at(q,56)!=make_piece(Color::black,PieceType::rook)))return false;
    if(q.en_passant_square!=no_square) {
        const int expected_rank=q.side_to_move==Color::white?5:2;
        if(rank_of(q.en_passant_square)!=expected_rank || piece_at(q,q.en_passant_square)!=Piece::none)return false;
        const int captured_square=static_cast<int>(q.en_passant_square)+(q.side_to_move==Color::white?-8:8);
        const int origin_square=static_cast<int>(q.en_passant_square)+(q.side_to_move==Color::white?8:-8);
        if(piece_at(q,static_cast<Square>(captured_square))!=make_piece(opposite(q.side_to_move),PieceType::pawn))return false;
        if(piece_at(q,static_cast<Square>(origin_square))!=Piece::none)return false;
    }
    p=q;return true;
}
std::string to_fen(const Position& p) {
    std::ostringstream out;
    for(int r=7;r>=0;--r) { int empty=0; for(int f=0;f<8;++f) { Piece q=piece_at(p,static_cast<Square>(r*8+f)); if(q==Piece::none){++empty;continue;} if(empty){out<<empty;empty=0;} out<<piece_char(q); } if(empty)out<<empty; if(r)out<<'/'; }
    out<<(p.side_to_move==Color::white?" w ":" b ");
    std::string c; if(p.castling.white_king_side)c+='K';if(p.castling.white_queen_side)c+='Q';if(p.castling.black_king_side)c+='k';if(p.castling.black_queen_side)c+='q';
    out<<(c.empty()?"-":c)<<" ";
    if(p.en_passant_square==no_square)out<<"-";else out<<static_cast<char>('a'+file_of(p.en_passant_square))<<static_cast<char>('1'+rank_of(p.en_passant_square));
    out<<" "<<p.halfmove_clock<<" "<<p.fullmove_number; return out.str();
}
}
