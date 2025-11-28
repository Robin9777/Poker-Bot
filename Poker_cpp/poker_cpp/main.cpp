#include <iostream>
#include <vector>
#include <algorithm>
#include <random>
#include <map>
#include <array>
#include <chrono>

///////////////////////////////////////////
// This Code enables you to simulate a win rate at a poker table depending on your hand, a number of player and a possible flop.
// It uses MonteCarlo simulation (Markov Chain) to generate games and compute the win rate.
///////////////////////////////////////////

enum class CardSuit {
    Hearts,
    Diamonds,
    Clubs,
    Spades
};

enum class CardRank {
    Two = 2, Three, Four, Five, Six, Seven, Eight, Nine, Ten,
    Jack, Queen, King, Ace
};

struct Card {
    CardRank rank;
    CardSuit suit;

    Card(CardRank k, CardSuit s) : rank(k), suit(s) {};

    bool operator==(const Card& other) const {
        return rank == other.rank && suit == other.suit;
    }

};

std::ostream& operator<<(std::ostream& os, const Card& c) {
    
    static const char* ranks[] = {
        "?", "?", 
        "2","3","4","5","6","7","8","9","10",
        "J","Q","K","A"
    };

    static const char* suits[] = { "♥", "♦", "♣", "♠" };

    int r = static_cast<int>(c.rank);
    int s = static_cast<int>(c.suit);

    os << ranks[r] << suits[s];
    return os;
}


// Construct the deck of 52 cards
class Deck {

private:
    std::vector<Card> cards;
    std::mt19937 rng; // Mersenne Twister random number generator

public:
    Deck();
    void reset();
    void shuffle();
    Card deal_one();
    int size() const;
    void remove_card(const Card& c);
};

// %%%%%%%%%%%%%%%%%%%      Deck definition      %%%%%%%%%%%%%%%%%
Deck::Deck() : rng(std::random_device{}()) {
    reset();
    shuffle();
}

void Deck::reset() {
    cards.clear();
    cards.reserve(52);

    for (int s = 0; s < 4; ++s) {
        for (int r = 2; r <= 14; ++r) {
            cards.emplace_back(static_cast<CardRank>(r), static_cast<CardSuit>(s));
        }
    }
}

void Deck::shuffle() {
    std::shuffle(cards.begin(), cards.end(), rng);
}

Card Deck::deal_one() {
    if (cards.empty()) {
        throw std::runtime_error("Plus de cartes dans le deck !");
    }
    Card c = cards.back();
    cards.pop_back();

    return c;
}

int Deck::size() const {
    return static_cast<int>(cards.size());
}

void Deck::remove_card(const Card& c) {
    auto it = std::find(cards.begin(), cards.end(), c);
    cards.erase(it);
}

struct HandValue {
    int rank;
    std::vector<int> tiebreakers;

    bool operator>(const HandValue& other) const {
        if (rank !=other.rank) return rank > other.rank;
        return tiebreakers > other.tiebreakers;
    }

    bool operator==(const HandValue& other) const {
        return rank == other.rank && tiebreakers == other.tiebreakers;
    }
    
};

HandValue evaluate_5_cards(const std::vector<Card>& cards) {

    HandValue hv;
    hv.rank = 1;
    hv.tiebreakers.clear();

    std::map<int,int> rank_count;
    std::map<CardSuit,int> suit_count;
    std::vector<int> ranks;

    for (const auto& c : cards) {
        int r = static_cast<int>(c.rank);
        ranks.push_back(r);
        rank_count[r]++;
        suit_count[c.suit]++;
    }

    std::sort(ranks.begin(), ranks.end(), std::greater<int>());

    bool flush = false;
    for (auto& p : suit_count) {
        if (p.second == 5) flush = true;
    }

    bool straight = false;
    int top_straight = 0;
    for (size_t i=0; i<=ranks.size()-5; i++) {
        bool ok = true;
        for (size_t j=0; j<4; j++) {
            if (ranks[i+j] != ranks[i+j+1]+1) ok = false;
        }
        if (ok) { straight = true; top_straight = ranks[i]; break; }
    }
    
    if (!straight) {
        std::vector<int> low_straight = {14,5,4,3,2};
        if (ranks == low_straight) { straight = true; top_straight = 5; }
    }

    int four = 0, three = 0;
    std::vector<int> pairs;
    for (auto& p : rank_count) {
        if (p.second == 4) four = p.first;
        if (p.second == 3) three = p.first;
        if (p.second == 2) pairs.push_back(p.first);
    }
    std::sort(pairs.rbegin(), pairs.rend());

    // Hands Ranking
    if (straight && flush) {
        hv.rank = 9; // quinte flush
        hv.tiebreakers = {top_straight};
    } else if (four) {
        hv.rank = 8; // quads
        hv.tiebreakers = {four};
        for (int r : ranks) if (r != four) { hv.tiebreakers.push_back(r); break; }
    } else if (three && !pairs.empty()) {
        hv.rank = 7; // full
        hv.tiebreakers = {three, pairs[0]};
    } else if (flush) {
        hv.rank = 6; // flush
        hv.tiebreakers = ranks;
    } else if (straight) {
        hv.rank = 5; // straight
        hv.tiebreakers = {top_straight};
    } else if (three) {
        hv.rank = 4; // brelan
        hv.tiebreakers.push_back(three);
        for (int r : ranks) if (r != three) hv.tiebreakers.push_back(r);
    } else if (pairs.size() >= 2) {
        hv.rank = 3; // double pair
        hv.tiebreakers = {pairs[0], pairs[1]};
        for (int r : ranks) if (r != pairs[0] && r != pairs[1]) hv.tiebreakers.push_back(r);
    } else if (pairs.size() == 1) {
        hv.rank = 2; // pair
        hv.tiebreakers = {pairs[0]};
        for (int r : ranks) if (r != pairs[0]) hv.tiebreakers.push_back(r);
    } else {
        hv.rank = 1; // high card
        hv.tiebreakers = ranks;
    }

    return hv;
}

HandValue evaluate_hand(const std::vector<Card>& player_cards,
                        const std::vector<Card>& board) {
    std::vector<Card> all_cards = player_cards;
    all_cards.insert(all_cards.end(), board.begin(), board.end());

    HandValue best;
    best.rank = 0;

    std::array<int,5> idx;
    for (int i=0; i<3; i++)
        for (int j=i+1; j<4; j++)
            for (int k=j+1; k<5; k++)
                for (int l=k+1; l<6; l++)
                    for (int m=l+1; m<7; m++) {
                        std::vector<Card> combo = {all_cards[i], all_cards[j], all_cards[k], all_cards[l], all_cards[m]};
                        HandValue hv = evaluate_5_cards(combo);
                        if (hv > best) best = hv;
                    }

    return best;
}

// %%%%%%%%%%%%%%%%%%%      Monte Carlo Simulation      %%%%%%%%%%%%%%%%%
double ProbaMonteCarlo(const std::vector<Card>& my_cards, int N, int n_players) {

    double win_iter{0};

    for (int i=0; i<N; i++){
        // Simulate a game
        Deck d;

        d.remove_card(my_cards[0]);
        d.remove_card(my_cards[1]);

        std::map<int, std::vector<Card>> opponents_hands;
        for (int p=0; p<n_players; p++) {
            Card c1 = d.deal_one();
            Card c2 = d.deal_one();
            opponents_hands[p] = {c1, c2};
        }

        std::vector<Card> board;
        for (int i = 0; i<5; i++){
            board.push_back(d.deal_one());
        }
        HandValue my_hand = evaluate_hand(my_cards, board);
        bool Defeated = false;
        int split_pot = 1;
        for (int p=0;p<n_players;p++){

            HandValue opp_hand = evaluate_hand(opponents_hands[p], board);

            if (opp_hand > my_hand) {
                Defeated = true;
                break;
            } else if (opp_hand == my_hand) {
                split_pot += 1;
            }

        }
        if (!Defeated) win_iter += 1.0/split_pot;

    }

    return win_iter/N;
}


double ProbaMonteCarlo_PostFlop(const std::vector<Card>& my_cards, const std::vector<Card>& board_of3, int N, int n_players) {

    // Simulate N games and compute win rate
    double win_iter{0};

    for (int i=0; i<N; i++){

        Deck d;

        d.remove_card(my_cards[0]);
        d.remove_card(my_cards[1]);

        for (const auto& c : board_of3) {
            d.remove_card(c);
        }

        std::map<int, std::vector<Card>> opponents_hands;
        for (int p=0; p<n_players; p++) {
            Card c1 = d.deal_one();
            Card c2 = d.deal_one();
            opponents_hands[p] = {c1, c2};
        }

        std::vector<Card> full_board = board_of3;
        while (full_board.size() < 5) {
            full_board.push_back(d.deal_one());
        }

        HandValue my_hand = evaluate_hand(my_cards, full_board);
        bool Defeated = false;
        int split_pot = 1;
        for (int p=0;p<n_players;p++){

            HandValue opp_hand = evaluate_hand(opponents_hands[p], full_board);

            if (opp_hand > my_hand) {
                Defeated = true;
                break;
            } else if (opp_hand == my_hand) {
                split_pot += 1;
            }

        }
        if (!Defeated) win_iter += 1.0/split_pot;

    }

    return win_iter/N;
}


// %%%%%%%%%%%%%%%%%%%      Main function      %%%%%%%%%%%%%%%%%
int main() {

    Deck d;

    // Input your hand here
    ///////////////////////////////////////////////
    Card my_card1(CardRank::Ace, CardSuit::Diamonds);
    Card my_card2(CardRank::King, CardSuit::Hearts);
    ///////////////////////////////////////////////

    std::vector<Card> my_cards = {my_card1, my_card2};

    // start timer
    auto start = std::chrono::high_resolution_clock::now();

    double result = ProbaMonteCarlo(my_cards, 2'500, 2);

    // end_timer
    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end - start;

    std::cout << "Your hand is: " << my_card1 << " " << my_card2 << std::endl;
    std::cout << "Win rate is: " << result << std::endl;
    std::cout << "Execution time: " << elapsed.count() << " seconds" << std::endl;
    std::cout << "----------------------------------------" << std::endl;

    /// Post-flop example : Input flop here
    ///////////////////////////////////////////////
    std::vector<Card> board_of3 = {
        Card(CardRank::Two, CardSuit::Diamonds),
        Card(CardRank::Four, CardSuit::Clubs),
        Card(CardRank::Five, CardSuit::Diamonds)
    };
    ///////////////////////////////////////////////

    double result_postflop = ProbaMonteCarlo_PostFlop(my_cards, board_of3, 2'500, 2);
    std::cout << "Post-flop Win rate is: " << result_postflop << std::endl;

    return 0;
}
