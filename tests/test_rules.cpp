#include "muse/rules.hpp"
#include <cstdlib>
#include <iostream>
#include <string>
#include <algorithm>
void check(bool v,const char* s){if(!v){std::cerr<<"FAIL: "<<s<<'\n';std::exit(1);}}
int main(){
    auto p=muse::starting_position();
    check(muse::perft(p,1)==20,"initial perft 1");
    check(muse::perft(p,2)==400,"initial perft 2");
    check(muse::perft(p,3)==8902,"initial perft 3");
    check(muse::perft(p,4)==197281,"initial perft 4");
    auto original=p;
    auto moves=muse::generate_legal_moves(p);
    check(moves.size()==20,"initial legal move count");
    muse::UndoState u; check(muse::make_move(p,moves.front(),u),"make move");
    muse::unmake_move(p,u); check(p==original,"make/unmake restores full state");
    check(muse::to_fen(p)=="rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1","starting FEN serialization");
    muse::Position parsed; check(muse::parse_fen(muse::to_fen(p),parsed),"FEN parse"); check(parsed==p,"FEN round trip");
    muse::Position malformed;
    check(!muse::parse_fen("4k3/8/8/8/8/8/8/4K3 w KK - 0 1",malformed),"duplicate castling flags rejected");
    check(!muse::parse_fen("4k3/8/8/8/8/8/8/P3K3 w - - 0 1",malformed),"pawn on first rank rejected");
    check(!muse::parse_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1 extra",malformed),"extra FEN fields rejected");
    check(!muse::parse_fen("4k3/8/8/8/8/8/8/4K3 w K - 0 1",malformed),"castling right without rook rejected");
    check(!muse::parse_fen("4k3/8/8/8/8/8/8/4K3 w - d5 0 1",malformed),"en-passant target on wrong rank rejected");
    check(!muse::parse_fen("8/8/8/8/8/8/4k3/4K3 w - - 0 1",malformed),"adjacent kings rejected");

    // FEN syntax parsing is distinct from standard-position legality validation.
    muse::Position side_to_move_checked;
    check(muse::parse_fen("k3r3/8/8/8/8/8/8/4K3 w - - 0 1",side_to_move_checked),
          "FEN parser accepts a position where the side to move is in check");
    check(muse::is_position_legal(side_to_move_checked),
          "position validator accepts check against the side to move");
    muse::Position previous_side_checked;
    check(muse::parse_fen("4k3/8/8/8/8/8/8/K3R3 w - - 0 1",previous_side_checked),
          "FEN parser preserves syntactically valid but unreachable position");
    check(!muse::is_position_legal(previous_side_checked),
          "position validator rejects check against the side not to move");

    muse::Position kiwi;
    check(muse::parse_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",kiwi),"Kiwipete FEN parse");
    check(muse::perft(kiwi,1)==48,"Kiwipete perft 1");
    check(muse::perft(kiwi,2)==2039,"Kiwipete perft 2");
    check(muse::perft(kiwi,3)==97862,"Kiwipete perft 3");

    muse::Position perft3;
    check(muse::parse_fen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",perft3),"Perft position 3 FEN");
    check(muse::perft(perft3,1)==14,"Perft position 3 depth 1");
    check(muse::perft(perft3,2)==191,"Perft position 3 depth 2");
    check(muse::perft(perft3,3)==2812,"Perft position 3 depth 3");
    check(muse::perft(perft3,4)==43238,"Perft position 3 depth 4");

    muse::Position perft4;
    check(muse::parse_fen("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",perft4),"Perft position 4 FEN");
    check(muse::perft(perft4,1)==6,"Perft position 4 depth 1");
    check(muse::perft(perft4,2)==264,"Perft position 4 depth 2");
    check(muse::perft(perft4,3)==9467,"Perft position 4 depth 3");

    muse::Position promotion;
    check(muse::parse_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1",promotion),"promotion FEN");
    auto pm=muse::generate_legal_moves(promotion);
    check(std::count_if(pm.begin(),pm.end(),[](const muse::Move& m){return m.is_promotion;})==4,"all four promotions generated");

    muse::Position ep;
    check(muse::parse_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1",ep),"en-passant FEN");
    auto em=muse::generate_legal_moves(ep);
    check(std::any_of(em.begin(),em.end(),[](const muse::Move& m){return m.is_en_passant;}),"en-passant move generated");

    muse::Position castle;
    check(muse::parse_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1",castle),"castling FEN");
    auto cm=muse::generate_legal_moves(castle);
    check(std::count_if(cm.begin(),cm.end(),[](const muse::Move& m){return m.is_castling;})==2,"both white castling moves generated");

    // An en-passant target without the capturable pawn must not create a move.
    muse::Position invalid_ep;
    check(!muse::parse_fen("4k3/8/8/4P3/8/8/8/4K3 w - d6 0 1",invalid_ep),"FEN rejects an en-passant target without the opposing pawn");

    // A generated move must never capture the opposing king, even for malformed positions.
    muse::Position adjacent_kings;
    check(muse::parse_fen("k7/8/8/8/8/8/8/R3K3 w - - 0 1",adjacent_kings),"king-capture defensive FEN parses");
    auto king_moves=muse::generate_pseudo_legal_moves(adjacent_kings);
    check(std::none_of(king_moves.begin(),king_moves.end(),[](const muse::Move& m){return m.from==0 && m.to==56;}),"rook never generates a king capture");

    // Move clocks saturate instead of wrapping and remain FEN-serializable.
    muse::Position halfmove_limit;
    check(muse::parse_fen("4k3/8/8/8/8/8/8/R3K3 w - - 65535 1",halfmove_limit),
          "halfmove-limit FEN parses");
    auto halfmove_moves=muse::generate_legal_moves(halfmove_limit);
    auto quiet_at_limit=std::find_if(halfmove_moves.begin(),halfmove_moves.end(),[](const muse::Move& m){
        return m.from==0 && m.to==8;
    });
    check(quiet_at_limit!=halfmove_moves.end(),"quiet move exists at halfmove limit");
    muse::UndoState halfmove_undo;
    check(muse::make_move(halfmove_limit,*quiet_at_limit,halfmove_undo),"quiet move at halfmove limit applies");
    check(halfmove_limit.halfmove_clock==65535,"halfmove clock saturates at uint16 maximum");
    muse::Position halfmove_roundtrip;
    check(muse::parse_fen(muse::to_fen(halfmove_limit),halfmove_roundtrip) &&
          halfmove_roundtrip==halfmove_limit,"saturated halfmove FEN round-trip");

    muse::Position fullmove_limit;
    check(muse::parse_fen("4k2r/8/8/8/8/8/8/4K3 b - - 17 65535",fullmove_limit),
          "fullmove-limit FEN parses");
    auto fullmove_moves=muse::generate_legal_moves(fullmove_limit);
    auto black_quiet=std::find_if(fullmove_moves.begin(),fullmove_moves.end(),[](const muse::Move& m){
        return m.from==63 && m.to==55;
    });
    check(black_quiet!=fullmove_moves.end(),"black quiet move exists at fullmove limit");
    muse::UndoState fullmove_undo;
    check(muse::make_move(fullmove_limit,*black_quiet,fullmove_undo),"black move at fullmove limit applies");
    check(fullmove_limit.fullmove_number==65535,"fullmove number saturates at uint16 maximum");
    muse::Position fullmove_roundtrip;
    check(muse::parse_fen(muse::to_fen(fullmove_limit),fullmove_roundtrip) &&
          fullmove_roundtrip==fullmove_limit,"saturated fullmove FEN round-trip");

    muse::Position pawn_reset;
    check(muse::parse_fen("4k3/8/8/8/8/8/4P3/4K3 w - - 65535 1",pawn_reset),
          "pawn-reset FEN parses");
    auto pawn_moves=muse::generate_legal_moves(pawn_reset);
    auto pawn_push=std::find_if(pawn_moves.begin(),pawn_moves.end(),[](const muse::Move& m){
        return m.from==12 && m.to==20;
    });
    check(pawn_push!=pawn_moves.end(),"pawn move exists at halfmove limit");
    muse::UndoState pawn_undo;
    check(muse::make_move(pawn_reset,*pawn_push,pawn_undo),"pawn move at halfmove limit applies");
    check(pawn_reset.halfmove_clock==0,"pawn move resets saturated halfmove clock");

    // Deterministic random legal play followed by full unwind must restore every state field.
    muse::Position random_position=muse::starting_position();
    const muse::Position random_start=random_position;
    std::vector<muse::UndoState> history;
    std::uint64_t rng=0x9E3779B97F4A7C15ULL;
    for(int ply=0;ply<400;++ply) {
        auto legal=muse::generate_legal_moves(random_position);
        if(legal.empty()) break;
        rng^=rng<<7; rng^=rng>>9; rng^=rng<<8;
        const auto& selected=legal[static_cast<std::size_t>(rng%legal.size())];
        muse::UndoState state;
        check(muse::make_move(random_position,selected,state),"random legal move applies");
        history.push_back(state);
    }
    for(auto it=history.rbegin();it!=history.rend();++it) muse::unmake_move(random_position,*it);
    check(random_position==random_start,"400-ply random make/unmake restores exact position");


    // Pin legality: the e2 rook may not expose its king by leaving the e-file.
    muse::Position pinned;
    check(muse::parse_fen("4r1k1/8/8/8/8/8/4R3/4K3 w - - 0 1",pinned),"pinned-piece FEN");
    auto pinned_moves=muse::generate_legal_moves(pinned);
    check(std::none_of(pinned_moves.begin(),pinned_moves.end(),[](const muse::Move& m){
        return m.from==12 && (m.to==11 || m.to==13);
    }),"pinned rook cannot move sideways");

    // En passant must be rejected when removing both pawns opens a rook line to the king.
    muse::Position ep_discovered;
    check(muse::parse_fen("4k3/8/8/K4Ppr/8/8/8/8 w - g6 0 1",ep_discovered),"en-passant discovered-check FEN");
    auto ep_discovered_moves=muse::generate_legal_moves(ep_discovered);
    check(std::none_of(ep_discovered_moves.begin(),ep_discovered_moves.end(),[](const muse::Move& m){
        return m.is_en_passant;
    }),"en-passant discovered check is illegal");

    // Castling is forbidden when the king starts in check or crosses/lands on an attacked square.
    muse::Position castle_in_check;
    check(muse::parse_fen("k3r3/8/8/8/8/8/8/4K2R w K - 0 1",castle_in_check),"castling while checked FEN");
    auto checked_castles=muse::generate_legal_moves(castle_in_check);
    check(std::none_of(checked_castles.begin(),checked_castles.end(),[](const muse::Move& m){return m.is_castling;}),
          "cannot castle out of check");

    muse::Position castle_through_check;
    check(muse::parse_fen("4kr2/8/8/8/8/8/8/4K2R w K - 0 1",castle_through_check),"castling-through-check FEN");
    auto through_check_moves=muse::generate_legal_moves(castle_through_check);
    check(std::none_of(through_check_moves.begin(),through_check_moves.end(),[](const muse::Move& m){return m.is_castling;}),
          "cannot castle through attacked transit square");

    muse::Position castle_into_check;
    check(muse::parse_fen("4k1r1/8/8/8/8/8/8/4K2R w K - 0 1",castle_into_check),"castling-into-check FEN");
    auto into_check_moves=muse::generate_legal_moves(castle_into_check);
    check(std::none_of(into_check_moves.begin(),into_check_moves.end(),[](const muse::Move& m){return m.is_castling;}),
          "cannot castle onto attacked destination square");

    // Checkmate and stalemate are distinguishable from legal moves plus check status.
    muse::Position checkmate;
    check(muse::parse_fen("7k/6Q1/5K2/8/8/8/8/8 b - - 0 1",checkmate),"checkmate FEN");
    check(muse::in_check(checkmate,muse::Color::black),"checkmate side is in check");
    check(muse::generate_legal_moves(checkmate).empty(),"checkmate side has no legal moves");

    muse::Position stalemate;
    check(muse::parse_fen("7k/5Q2/5K2/8/8/8/8/8 b - - 0 1",stalemate),"stalemate FEN");
    check(!muse::in_check(stalemate,muse::Color::black),"stalemate side is not in check");
    check(muse::generate_legal_moves(stalemate).empty(),"stalemate side has no legal moves");

    // Promotion captures and corner-rook capture must update state and rights correctly.
    muse::Position promotion_capture;
    check(muse::parse_fen("4k2r/6P1/8/8/8/8/8/4K3 w k - 0 1",promotion_capture),"promotion-capture FEN");
    auto promotion_capture_moves=muse::generate_legal_moves(promotion_capture);
    check(std::count_if(promotion_capture_moves.begin(),promotion_capture_moves.end(),[](const muse::Move& m){
        return m.is_promotion && m.to==63;
    })==4,"all four capture-promotions generated");

    muse::Position rook_capture;
    check(muse::parse_fen("4k2r/8/8/8/8/8/8/4K2R w k - 0 1",rook_capture),"corner-rook capture FEN");
    auto rook_capture_moves=muse::generate_legal_moves(rook_capture);
    auto capture_black_rook=std::find_if(rook_capture_moves.begin(),rook_capture_moves.end(),[](const muse::Move& m){
        return m.from==7 && m.to==63;
    });
    check(capture_black_rook!=rook_capture_moves.end(),"white rook can capture corner rook");
    muse::UndoState rook_capture_undo;
    check(muse::make_move(rook_capture,*capture_black_rook,rook_capture_undo),"corner-rook capture applies");
    check(!rook_capture.castling.black_king_side,"capturing corner rook clears opponent castling right");
    muse::unmake_move(rook_capture,rook_capture_undo);
    check(rook_capture.castling.black_king_side,"unmake restores opponent castling right");

    std::cout<<"Rules and perft tests passed\\n";
}
