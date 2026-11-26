#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <cstring>

const int ARENA_W = 15;      // arena hanya 1 baris, 15 petak
const int POOL_SIZE = 3;     // jumlah musuh yang aktif bersamaan
const int TARGET_KILL = 10;  // menang jika 10 musuh dikalahkan

// ======================= ENTITY =======================
class Player {
public:
    int x = ARENA_W / 2;
    int score = 0;
    int moves = 0;
    void moveLeft()  { if (x > 0) { x--; moves++; } }
    void moveRight() { if (x < ARENA_W - 1) { x++; moves++; } }
};

class Enemy {
public:
    int id;
    int x = 0;
    bool active = false;
    explicit Enemy(int i) : id(i) {}
};

// ======================= OBJECT POOL =======================
class EnemyPool {
    std::vector<Enemy> pool;
public:
    explicit EnemyPool(int size) {
        pool.reserve(size);
        for (int i = 0; i < size; i++) pool.emplace_back(i + 1);   // dibuat SEKALI di awal
    }
    Enemy* acquire(int x) {
        for (auto& e : pool) {
            if (!e.active) {
                e.x = x; e.active = true;
                std::cout << "  [POOL] Enemy #" << e.id << " diambil dari pool, muncul di petak "
                          << x << " (aktif=" << activeCount() << "/" << pool.size() << ")\n";
                return &e;
            }
        }
        std::cout << "  [POOL] Pool habis\n";
        return nullptr;
    }
    void release(Enemy& e) {
        e.active = false;
        std::cout << "  [POOL] Enemy #" << e.id << " dikembalikan ke pool (aktif="
                  << activeCount() << "/" << pool.size() << ")\n";
    }
    int activeCount() const { int c = 0; for (auto& e : pool) if (e.active) c++; return c; }
    int size() const { return (int)pool.size(); }
    std::vector<Enemy>& all() { return pool; }
};

// ======================= COMMAND =======================
class Command {
public:
    virtual ~Command() = default;
    virtual void execute(Player& p) = 0;
};

class MoveLeftCommand : public Command {
public:
    void execute(Player& p) override {
        p.moveLeft();
        std::cout << "  [CMD] MoveLeftCommand  -> robot di petak " << p.x << "\n";
    }
};

class MoveRightCommand : public Command {
public:
    void execute(Player& p) override {
        p.moveRight();
        std::cout << "  [CMD] MoveRightCommand -> robot di petak " << p.x << "\n";
    }
};

// ======================= GAME (GAME LOOP) =======================
class Game {
    Player player;
    EnemyPool pool;
    MoveLeftCommand  cmdLeft;
    MoveRightCommand cmdRight;
    Command* pendingCmd = nullptr;
    std::mt19937 rng;
    bool running = true;
    bool demo;
    int frame = 0;

    bool occupied(int x) {
        if (x == player.x) return true;
        for (auto& e : pool.all()) if (e.active && e.x == x) return true;
        return false;
    }
    // petak acak selain posisi robot (dan selain petak musuh lain)
    int randomFreeCell() {
        std::uniform_int_distribution<int> dist(0, ARENA_W - 1);
        int x;
        do { x = dist(rng); } while (occupied(x));
        return x;
    }
    void spawnEnemy() { pool.acquire(randomFreeCell()); }

    void processInput() {                                    // 1. INPUT
        char c = '.';
        if (demo) {                                          // bot: menuju musuh terdekat
            int best = -1;
            for (auto& e : pool.all())
                if (e.active && (best < 0 || std::abs(e.x - player.x) < std::abs(best - player.x))) best = e.x;
            c = (best > player.x) ? 'd' : (best < player.x) ? 'a' : '.';
            std::cout << "Input (bot): " << c << "\n";
        } else {
            std::string line;
            std::cout << "Input (a=kiri, d=kanan, q=keluar) lalu Enter: ";
            if (!std::getline(std::cin, line)) { running = false; return; }
            if (!line.empty()) c = line[0];
            if (c == 'q' || c == 'Q') { running = false; return; }
            if (c == 'A') c = 'a';
            if (c == 'D') c = 'd';
        }
        // input TIDAK langsung memanggil aksi, tetapi dibungkus menjadi objek Command
        pendingCmd = nullptr;
        if (c == 'a') pendingCmd = &cmdLeft;
        else if (c == 'd') pendingCmd = &cmdRight;
        if (pendingCmd) pendingCmd->execute(player);
    }

    void update() {                                          // 2. UPDATE
        for (auto& e : pool.all()) {
            if (e.active && e.x == player.x) {               // robot di petak yang sama -> musuh mati
                player.score++;
                std::cout << "  [KILL] Robot menghancurkan Enemy #" << e.id << " di petak " << e.x
                          << " (skor=" << player.score << ")\n";
                pool.release(e);
                if (player.score < TARGET_KILL) spawnEnemy();   // muncul lagi di petak acak
            }
        }
        if (player.score >= TARGET_KILL) {
            running = false;
            std::cout << "  [INFO] Target " << TARGET_KILL << " musuh tercapai!\n";
        }
    }

    void render() {                                          // 3. RENDER
        std::string row(ARENA_W, '.');
        for (auto& e : pool.all()) if (e.active) row[e.x] = 'E';
        row[player.x] = 'R';
        std::cout << "  [" << row << "]\n";
        std::string idx = "   ";
        for (int i = 0; i < ARENA_W; i++) idx += char('0' + i % 10);
        std::cout << idx << "\n";
        std::cout << "  Skor:" << player.score << "/" << TARGET_KILL
                  << "  Langkah:" << player.moves
                  << "  Musuh aktif:" << pool.activeCount() << "/" << pool.size() << "\n";
    }

public:
    Game(bool d, unsigned seed) : pool(POOL_SIZE), rng(seed), demo(d) {}

    void run() {
        std::cout << "=== ROBOT DEFENSE ARENA (1 BARIS) ===\n";
        std::cout << "Pool musuh dibuat sekali: " << pool.size() << " objek\n";
        for (int i = 0; i < POOL_SIZE; i++) spawnEnemy();
        std::cout << "\n--- Frame 0 (kondisi awal) ---\n";
        render();
        while (running) {                                    // GAME LOOP
            frame++;
            std::cout << "\n--- Frame " << frame << " ---\n";
            processInput();
            if (!running) break;
            update();
            render();
        }
        std::cout << "\n=== GAME SELESAI ===\n";
        std::cout << (player.score >= TARGET_KILL ? "Hasil: MENANG" : "Hasil: BERHENTI")
                  << " | Skor: " << player.score << " | Langkah: " << player.moves
                  << " | Frame: " << frame << "\n";
    }
};

int main(int argc, char** argv) {
    bool demo = (argc > 1 && std::strcmp(argv[1], "--demo") == 0);
    unsigned seed = demo ? 7u : std::random_device{}();
    Game game(demo, seed);
    game.run();
    return 0;
}