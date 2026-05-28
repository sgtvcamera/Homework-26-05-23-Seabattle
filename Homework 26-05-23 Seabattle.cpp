
#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>
#include <cctype>
#include <thread>
#include <chrono>
#include <algorithm>
#include <conio.h>

 // ============================================================================
 // CONSTANTS & ENUMS
 // ============================================================================
const int BOARD_SIZE = 10;
const std::vector<int> SHIP_SIZES = { 4, 3, 3, 2, 2, 2, 1, 1, 1, 1 };

enum class Cell { EMPTY, SHIP, HIT, MISS, SUNK };
enum class Direction { HORIZONTAL, VERTICAL };

struct Point {
    int x, y;
    bool operator==(const Point& other) const { return x == other.x && y == other.y; }
};

// Custom Exceptions for Game Control
class GameRestartException : public std::exception {};
class GameExitException : public std::exception {};

// ============================================================================
// BOARD CLASS
// ============================================================================
class Board {
private:
    std::vector<std::vector<Cell>> grid;
    int shipsRemaining;

    // Check if the area around the ship is clear
    bool isAreaClear(int startX, int startY, int size, Direction dir) const {
        for (int i = -1; i <= size; ++i) {
            for (int j = -1; j <= 1; ++j) {
                int cx = startX + (dir == Direction::HORIZONTAL ? i : j);
                int cy = startY + (dir == Direction::HORIZONTAL ? j : i);

                if (cx >= 0 && cx < BOARD_SIZE && cy >= 0 && cy < BOARD_SIZE) {
                    if (grid[cy][cx] != Cell::EMPTY) return false;
                }
            }
        }
        return true;
    }

    // Check if a ship is completely sunk
    void checkAndMarkSunk(int x, int y) {
        std::vector<Point> shipCells;
        shipCells.push_back({ x, y });

        // Traverse to find all connected HIT cells
        for (int i = 0; i < shipCells.size(); ++i) {
            Point p = shipCells[i];
            int dx[] = { -1, 1, 0, 0 };
            int dy[] = { 0, 0, -1, 1 };
            for (int d = 0; d < 4; ++d) {
                int nx = p.x + dx[d], ny = p.y + dy[d];
                if (nx >= 0 && nx < BOARD_SIZE && ny >= 0 && ny < BOARD_SIZE) {
                    if (grid[ny][nx] == Cell::SHIP) return; // Still floating parts exist
                    if (grid[ny][nx] == Cell::HIT) {
                        bool alreadyAdded = false;
                        for (const auto& sc : shipCells) {
                            if (sc.x == nx && sc.y == ny) alreadyAdded = true;
                        }
                        if (!alreadyAdded) shipCells.push_back({ nx, ny });
                    }
                }
            }
        }

        // If we reach here, the whole ship is sunk. Mark it.
        for (const auto& p : shipCells) {
            grid[p.y][p.x] = Cell::SUNK;
        }
        shipsRemaining--;
    }

public:
    Board() : grid(BOARD_SIZE, std::vector<Cell>(BOARD_SIZE, Cell::EMPTY)), shipsRemaining(SHIP_SIZES.size()) {}

    bool placeShip(int x, int y, int size, Direction dir) {
        if (dir == Direction::HORIZONTAL && x + size > BOARD_SIZE) return false;
        if (dir == Direction::VERTICAL && y + size > BOARD_SIZE) return false;

        if (!isAreaClear(x, y, size, dir)) return false;

        for (int i = 0; i < size; ++i) {
            int cx = x + (dir == Direction::HORIZONTAL ? i : 0);
            int cy = y + (dir == Direction::VERTICAL ? i : 0);
            grid[cy][cx] = Cell::SHIP;
        }
        return true;
    }

    void autoPlaceShips() {
        grid.assign(BOARD_SIZE, std::vector<Cell>(BOARD_SIZE, Cell::EMPTY));
        shipsRemaining = SHIP_SIZES.size();

        for (int size : SHIP_SIZES) {
            bool placed = false;
            while (!placed) {
                int x = std::rand() % BOARD_SIZE;
                int y = std::rand() % BOARD_SIZE;
                Direction dir = (std::rand() % 2 == 0) ? Direction::HORIZONTAL : Direction::VERTICAL;
                placed = placeShip(x, y, size, dir);
            }
        }
    }

    // Returns true if HIT or SUNK, false if MISS
    bool receiveAttack(int x, int y) {
        if (grid[y][x] == Cell::SHIP) {
            grid[y][x] = Cell::HIT;
            checkAndMarkSunk(x, y);
            return true;
        }
        else if (grid[y][x] == Cell::EMPTY) {
            grid[y][x] = Cell::MISS;
            return false;
        }
        return false; // Already hit here
    }

    Cell getCell(int x, int y) const { return grid[y][x]; }
    bool isAllSunk() const { return shipsRemaining == 0; }
    bool isValidTarget(int x, int y) const {
        return grid[y][x] == Cell::EMPTY || grid[y][x] == Cell::SHIP;
    }

    void print(bool hideShips = false) const {
        std::cout << "  A B C D E F G H I J\n";
        for (int y = 0; y < BOARD_SIZE; ++y) {
            std::cout << y << (y == 10 ? "" : " "); // Formatting for row numbers
            for (int x = 0; x < BOARD_SIZE; ++x) {
                switch (grid[y][x]) {
                case Cell::EMPTY: std::cout << ". "; break;
                case Cell::SHIP:  std::cout << (hideShips ? ". " : "O "); break;
                case Cell::HIT:   std::cout << "X "; break;
                case Cell::SUNK:  std::cout << "# "; break;
                case Cell::MISS:  std::cout << "* "; break;
                }
            }
            std::cout << "\n";
        }
    }
};

// ============================================================================
// PLAYER CLASSES
// ============================================================================
class Player {
protected:
    std::string name;
public:
    Board board;

    Player(const std::string& n) : name(n) {}
    virtual ~Player() {}

    std::string getName() const { return name; }
    virtual void setupBoard() = 0;
    virtual Point getMove(Board& enemyBoard) = 0;
};

class HumanPlayer : public Player {
private:
    Point parseInput(const std::string& input) {
        if (input.length() < 2 || input.length() > 3) return { -1, -1 };
        int x = std::toupper(input[0]) - 'A';
        int y = std::stoi(input.substr(1));
        if (x < 0 || x >= BOARD_SIZE || y < 0 || y >= BOARD_SIZE) return { -1, -1 };
        return { x, y };
    }

public:
    HumanPlayer(const std::string& n) : Player(n) {}

    void setupBoard() override {
        std::string choice;
        std::cout << name << ", do you want to place ships manually (m) or auto (a)? ";
        std::cin >> choice;

        if (choice == "m" || choice == "M") {
            for (int size : SHIP_SIZES) {
                bool placed = false;
                while (!placed) {
                    board.print(false);
                    std::cout << "Place ship of size " << size << ".\n";
                    std::cout << "Enter starting coordinate (e.g., A0) and direction (h/v): ";
                    std::string coord, dirStr;
                    std::cin >> coord >> dirStr;

                    Point p = parseInput(coord);
                    Direction dir = (dirStr == "h" || dirStr == "H") ? Direction::HORIZONTAL : Direction::VERTICAL;

                    if (p.x != -1 && board.placeShip(p.x, p.y, size, dir)) {
                        placed = true;
                    }
                    else {
                        std::cout << "Invalid placement! Try again.\n";
                    }
                }
            }
        }
        else {
            board.autoPlaceShips();
            std::cout << "Ships placed automatically.\n";
        }
    }

    Point getMove(Board& enemyBoard) override {
        std::string input;
        while (true) {
            std::cout << "\n" << name << "'s turn. \n";
            std::cout << "Commands: [A0-J9] to shoot, 'pause', 'restart', 'exit'.\n";
            std::cout << "Action: ";
            std::cin >> input;

            if (input == "pause") {
                std::cout << "Game Paused. Type 'resume' to continue: ";
                while (input != "resume") std::cin >> input;
                continue;
            }
            else if (input == "restart") {
                throw GameRestartException();
            }
            else if (input == "exit") {
                throw GameExitException();
            }

            Point p = parseInput(input);
            if (p.x != -1 && enemyBoard.isValidTarget(p.x, p.y)) {
                return p;
            }
            std::cout << "Invalid coordinate or already fired there. Try again.\n";
        }
    }
};

class ComputerPlayer : public Player {
private:
    bool isSmart;
    std::vector<Point> potentialTargets; // For smart AI

    void addAdjacentTargets(int x, int y, const Board& enemyBoard) {
        int dx[] = { -1, 1, 0, 0 };
        int dy[] = { 0, 0, -1, 1 };
        for (int d = 0; d < 4; ++d) {
            int nx = x + dx[d], ny = y + dy[d];
            if (nx >= 0 && nx < BOARD_SIZE && ny >= 0 && ny < BOARD_SIZE) {
                if (enemyBoard.isValidTarget(nx, ny)) {
                    potentialTargets.push_back({ nx, ny });
                }
            }
        }
    }

public:
    ComputerPlayer(const std::string& n, bool smart) : Player(n), isSmart(smart) {}

    void setupBoard() override {
        board.autoPlaceShips();
    }

    Point getMove(Board& enemyBoard) override {
        std::this_thread::sleep_for(std::chrono::milliseconds(500)); // Delay for realism
        Point p = { -1, -1 };

        if (isSmart && !potentialTargets.empty()) {
            // Target Mode: shoot at potential adjacent cells
            p = potentialTargets.back();
            potentialTargets.pop_back();

            // Clean up invalid targets from queue
            while (!enemyBoard.isValidTarget(p.x, p.y) && !potentialTargets.empty()) {
                p = potentialTargets.back();
                potentialTargets.pop_back();
            }
        }

        // Hunt Mode: Random shot
        if (p.x == -1 || !enemyBoard.isValidTarget(p.x, p.y)) {
            do {
                p.x = std::rand() % BOARD_SIZE;
                p.y = std::rand() % BOARD_SIZE;
            } while (!enemyBoard.isValidTarget(p.x, p.y));
        }

        // Evaluate if the shot will be a hit to feed the smart AI for next turn
        if (isSmart && enemyBoard.getCell(p.x, p.y) == Cell::SHIP) {
            addAdjacentTargets(p.x, p.y, enemyBoard);
        }

        char col = 'A' + p.x;
        std::cout << name << " shoots at " << col << p.y << "...\n";
        return p;
    }

    // Clear AI memory on restart
    void resetAI() { potentialTargets.clear(); }
};

// ============================================================================
// GAME MANAGER
// ============================================================================
class GameManager {
private:
    Player* p1;
    Player* p2;

    void clearScreen() {
        // Simple cross-platform terminal clear
        std::cout << std::string(50, '\n');
    }

    void displayState(bool hideP2Ships) {
        std::cout << "========================================\n";
        std::cout << "         " << p2->getName() << "'s Board (Enemy)\n";
        p2->board.print(hideP2Ships);
        std::cout << "----------------------------------------\n";
        std::cout << "         " << p1->getName() << "'s Board (Yours)\n";
        p1->board.print(false);
        std::cout << "========================================\n";
    }

    void gameLoop(bool cvcMode) {
        Player* current = p1;
        Player* enemy = p2;

        while (true) {
            if (_kbhit()) { 
                char ch = _getch(); 
                if (ch == 27) { 
                    std::cout << "\n[!] The game is breaked by user (ESC).\n";
                    break; 
                }
            }
            if (!cvcMode && current == p1) {
                displayState(true);
            }
            else if (cvcMode) {
                displayState(false); // See everything in CvC
                std::this_thread::sleep_for(std::chrono::milliseconds(1000));
            }

            Point shot = current->getMove(enemy->board);
            bool isHit = enemy->board.receiveAttack(shot.x, shot.y);

            if (isHit) {
                std::cout << "*** HIT! ***\n";
                if (enemy->board.isAllSunk()) {
                    std::cout << "\n========================================\n";
                    std::cout << " WINNER: " << current->getName() << "!\n";
                    std::cout << "========================================\n";
                    break;
                }
            }
            else {
                std::cout << "--- MISS ---\n";
                std::swap(current, enemy); // Switch turns
            }
        }
    }

public:
    GameManager() : p1(nullptr), p2(nullptr) {}
    ~GameManager() {
        delete p1;
        delete p2;
    }

    void start() {
        std::srand(static_cast<unsigned>(std::time(nullptr)));

        while (true) {
            try {
                clearScreen();
                std::cout << "========================================\n";
                std::cout << "              BATTLESHIP                \n";
                std::cout << "========================================\n";
                std::cout << "1. Player vs Computer\n";
                std::cout << "2. Computer vs Computer\n";
                std::cout << "3. Exit\n";
                std::cout << "Choose mode: ";

                int mode;
                std::cin >> mode;

                if (mode == 3) break;

                delete p1; delete p2; // Clean previous game

                if (mode == 1) {
                    p1 = new HumanPlayer("Player 1");

                    std::cout << "Computer AI Level (0 = Random, 1 = Smart): ";
                    int aiLevel; std::cin >> aiLevel;
                    p2 = new ComputerPlayer("Computer", aiLevel == 1);

                    p1->setupBoard();
                    p2->setupBoard();
                    gameLoop(false);

                }
                else if (mode == 2) {
                    p1 = new ComputerPlayer("Computer 1", true);
                    p2 = new ComputerPlayer("Computer 2", true);

                    p1->setupBoard();
                    p2->setupBoard();
                    gameLoop(true);
                }

                std::cout << "\nGame Over. Press Enter to return to menu...";
                std::cin.ignore(); std::cin.get();

            }
            catch (const GameRestartException&) {
                std::cout << "\n--- RESTARTING GAME ---\n";
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
            catch (const GameExitException&) {
                std::cout << "\n--- EXITING GAME ---\n";
                break;
            }
        }
    }
};

// ============================================================================
// MAIN FUNCTION
// ============================================================================
int main() {
    GameManager game;
    game.start();
    return 0;
}