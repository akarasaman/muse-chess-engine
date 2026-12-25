#include "muse/attacks.hpp"
#include "muse/rules.hpp"
#include <array>
#include <bit>
#include <cstddef>
namespace muse {
namespace {
constexpr bool inside(int f,int r) noexcept { return f>=0&&f<8&&r>=0&&r<8; }
constexpr std::array<std::array<int,2>,8> knight{{
 {{1,2}},{{2,1}},{{2,-1}},{{1,-2}},{{-1,-2}},{{-2,-1}},{{-2,1}},{{-1,2}}
}};
constexpr std::array<std::array<int,2>,8> directions{{
 {{1,0}},{{-1,0}},{{0,1}},{{0,-1}},{{1,1}},{{1,-1}},{{-1,1}},{{-1,-1}}
}};
Bitboard leaper(Square s,const std::array<std::array<int,2>,8>& offsets) noexcept {
 Bitboard out=0; const int f=file_of(s),r=rank_of(s);
 for(const auto& d:offsets) if(inside(f+d[0],r+d[1]))
  out|=square_bb(static_cast<Square>((r+d[1])*8+f+d[0]));
 return out;
}
Bitboard pawn(Square s,Color c) noexcept {
 Bitboard out=0; const int f=file_of(s),r=rank_of(s)+(c==Color::white?1:-1);
 if(!inside(f,r)) return 0;
 for(int df:{-1,1}) if(inside(f+df,r))
  out|=square_bb(static_cast<Square>(r*8+f+df));
 return out;
}
Bitboard slider(const Position& p,Square s,bool orthogonal,bool diagonal) noexcept {
 Bitboard out=0; const int f=file_of(s),r=rank_of(s);
 for(std::size_t i=0;i<directions.size();++i) {
  const bool ortho=i<4;
  if((ortho&&!orthogonal)||(!ortho&&!diagonal)) continue;
  for(int n=1;n<8;++n) {
   const int tf=f+directions[i][0]*n,tr=r+directions[i][1]*n;
   if(!inside(tf,tr)) break;
   const Square target=static_cast<Square>(tr*8+tf);
   out|=square_bb(target);
   if(piece_at(p,target)!=Piece::none) break;
  }
 }
 return out;
}
}
bool AttackMap::is_attacked(Color c,Square s) const noexcept { return attackers(c,s)!=0; }
std::uint8_t AttackMap::attackers(Color c,Square s) const noexcept {
 const auto ci=static_cast<std::size_t>(c);
 return ci<count.size()&&s<64?count[ci][s]:0;
}
Bitboard attacks_from(const Position& p,Square s) noexcept {
 if(s>=64) return 0;
 const Piece piece=piece_at(p,s);
 if(piece==Piece::none) return 0;
 const int code=static_cast<int>(piece);
 const Color color=code<=6?Color::white:Color::black;
 const PieceType type=static_cast<PieceType>((code-1)%6);
 switch(type) {
 case PieceType::pawn: return pawn(s,color);
 case PieceType::knight: return leaper(s,knight);
 case PieceType::bishop: return slider(p,s,false,true);
 case PieceType::rook: return slider(p,s,true,false);
 case PieceType::queen: return slider(p,s,true,true);
 case PieceType::king: return leaper(s,directions);
 }
 return 0;
}
AttackMap generate_attack_map(const Position& p) noexcept {
 AttackMap out{};
 for(std::size_t c=0;c<2;++c) for(std::size_t t=0;t<6;++t) {
  Bitboard pieces=p.pieces[c][t];
  while(pieces) {
   const Square from=static_cast<Square>(std::countr_zero(pieces));
   pieces&=pieces-1;
   const Bitboard attacks=attacks_from(p,from);
   out.by_color[c]|=attacks;
   out.by_piece_type[c][t]|=attacks;
   Bitboard targets=attacks;
   while(targets) {
    const Square target=static_cast<Square>(std::countr_zero(targets));
    targets&=targets-1;
    ++out.count[c][target];
   }
  }
 }
 return out;
}
} // namespace muse
