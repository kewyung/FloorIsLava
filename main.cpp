#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <mach-o/dyld.h>
#include <libgen.h>
#include <unistd.h>
#endif
#include <SFML/Graphics.hpp>
#include <iostream>
#include <string>
#include <cmath>
#include <optional>
#include <iomanip>
#include <sstream>
#include <filesystem>
#include "picosha2.h"

class Game {
public:
    sf::RenderWindow window;
    sf::Texture pTex, sTex;
    sf::Sprite playerSprite, sofaSprite;
    sf::Font font;
    sf::Text totalText, currentText, balanceText, statusText, btnText, btnText2, levelText;
    sf::RectangleShape jumpBtn, collectBtn;
    sf::Clock waitClock;
    bool isWaiting = false;

    // 🔥 추가 (핵심)
    bool stopRequested = false;

    sf::CircleShape pFallback;
    sf::RectangleShape sFallback;
    bool pLoaded = false, sLoaded = false;

    int level = 1;
    long double currentMult = 1.0, crashPoint = 0.0, balance = 10000.00, accumulatedWin = 1.0;
    int nonce = 0;
    bool isJumping = false, isGrounded = true, isCrashed = false, isPaused = false;

    sf::Vector2f startPos = {150.f, 220.f}, sofaPos = {450.f, 280.f};
    float jumpTime = 0.0f;

    Game() :
        window(sf::VideoMode({800, 450}), "Indiana Jones: Betting Crash"),
        playerSprite(pTex), sofaSprite(sTex),
        totalText(font), currentText(font), balanceText(font), statusText(font),
        btnText(font), btnText2(font), levelText(font)
    {
        window.setFramerateLimit(60);

        pLoaded = pTex.loadFromFile("player.png");
        sLoaded = sTex.loadFromFile("sofa.png");

        if (!font.openFromFile("arial.ttf")) {
            font.openFromFile("/Library/Fonts/Arial.ttf");
        }

        pFallback.setRadius(35.f); pFallback.setFillColor(sf::Color::Red); pFallback.setOrigin({35.f, 35.f});
        sFallback.setSize({150.f, 50.f}); sFallback.setFillColor(sf::Color::Blue); sFallback.setOrigin({75.f, 25.f});
        sFallback.setPosition(sofaPos);

        if (pLoaded) {
            playerSprite.setTexture(pTex, true);
            playerSprite.setScale({0.3f, 0.3f});
            auto b = playerSprite.getLocalBounds();
            playerSprite.setOrigin({b.size.x/2.f, b.size.y/2.f});
        }
        if (sLoaded) {
            sofaSprite.setTexture(sTex, true);
            sofaSprite.setScale({0.4f, 0.4f});
            auto b = sofaSprite.getLocalBounds();
            sofaSprite.setOrigin({b.size.x/2.f, b.size.y/2.f});
            sofaSprite.setPosition(sofaPos);
        }

        auto setupT = [&](sf::Text& t, int sz, sf::Color c) {
            t.setCharacterSize(sz);
            t.setFillColor(c);
        };

        setupT(totalText, 24, sf::Color::Black);
        setupT(currentText, 24, sf::Color::Blue);
        setupT(balanceText, 22, sf::Color(0, 100, 0));
        setupT(statusText, 45, sf::Color::Red);
        setupT(btnText, 16, sf::Color::White);
        setupT(btnText2, 16, sf::Color::White);
        setupT(levelText, 45, sf::Color(70, 70, 70));

        balanceText.setPosition({20, 20});

        jumpBtn.setSize({150.f, 50.f});
        jumpBtn.setFillColor(sf::Color(46, 204, 113));
        jumpBtn.setPosition({325.f, 370.f});

        collectBtn.setSize({150.f, 50.f});
        collectBtn.setFillColor(sf::Color(52, 152, 219));
        collectBtn.setPosition({420.f, 370.f});

        resetPositions(true);
    }

    std::string formatMoney(long double val) {
        std::stringstream ss;
        ss << "$" << std::fixed << std::setprecision(2) << val;
        return ss.str();
    }

    void generateCrashPoint() {
        nonce++;
        std::string hash;
        picosha2::hash256_hex_string("seed" + std::to_string(nonce), hash);
        unsigned long long val = std::stoull(hash.substr(0, 13), nullptr, 16);

        long double max_r = std::pow(2.0L, 52.0L);
        crashPoint = std::floor((max_r / (max_r - (long double)val)) * 100.0L) / 100.0L;

        if (crashPoint < 1.01L) crashPoint = 1.01L;
    }

    void resetPositions(bool fullReset) {
        playerSprite.setPosition(startPos);
        pFallback.setPosition(startPos);

        isGrounded = true;
        isJumping = false;
        isCrashed = false;
        isPaused = false;
        isWaiting = false;
        stopRequested = false;

        jumpBtn.setFillColor(sf::Color(46, 204, 113));
        btnText.setString(fullReset ? "START BET" : "JUMP NEXT");

        statusText.setString(""); // 🔥 추가 (핵심)

        if (fullReset) {
            level = 1;
            accumulatedWin = 1.0L;
        }

        currentMult = 1.0L;
        updateBtnPos();
    }

    void updateBtnPos() {
        auto bt = btnText.getLocalBounds();
        btnText.setOrigin({bt.size.x/2.f, bt.size.y/2.f});
        btnText.setPosition({jumpBtn.getPosition().x + 75.f, 395.f});

        auto bt2 = btnText2.getLocalBounds();
        btnText2.setOrigin({bt2.size.x/2.f, bt2.size.y/2.f});
        btnText2.setPosition({collectBtn.getPosition().x + 75.f, 395.f});
    }

    void handleInput() {
        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) window.close();
            if (isWaiting) continue;

            if (const auto* m = event->getIf<sf::Event::MouseButtonReleased>()) {
                if (m->button == sf::Mouse::Button::Left) {

                    sf::Vector2f p = window.mapPixelToCoords(sf::Mouse::getPosition(window));

                    if (jumpBtn.getGlobalBounds().contains(p)) {

                        if (isPaused) {
                            accumulatedWin *= currentMult;

                            if (level < 10) {
                                level++;
                                isPaused = false;
                                isGrounded = false;
                                isJumping = true;
                                jumpTime = 0.f;
                                currentMult = 1.0L;
                                generateCrashPoint();

                                jumpBtn.setFillColor(sf::Color(231, 76, 60));
                                btnText.setString("STOP");
                                updateBtnPos();
                            } else {
                                triggerCollect();
                            }
                        }
                        else if (isGrounded && !isCrashed && !isJumping) {
                            if (balance < 1.0) return;

                            balance -= 1.0;
                            accumulatedWin = 1.0L;

                            isJumping = true;
                            isGrounded = false;
                            jumpTime = 0.f;
                            currentMult = 1.0L;

                            generateCrashPoint();

                            jumpBtn.setFillColor(sf::Color(231, 76, 60));
                            btnText.setString("STOP");
                            updateBtnPos();
                        }
                        else if (!isGrounded && !isJumping && !isCrashed) {
                            // 🔥 STOP 요청만 넣음
                            stopRequested = true;
                        }
                    }

                    if (isPaused && collectBtn.getGlobalBounds().contains(p)) {
                        triggerCollect();
                    }
                }
            }
        }
    }

    void triggerCollect() {
        long double win = accumulatedWin * currentMult;
        balance += win;

        statusText.setFillColor(sf::Color(0, 150, 0));
        statusText.setString("You win " + formatMoney(win) + "!");

        auto st = statusText.getLocalBounds();
        statusText.setOrigin({st.size.x/2.f, st.size.y/2.f});
        statusText.setPosition({400.f, 200.f});

        isWaiting = true;
        waitClock.restart();
    }

    void update() {
        if (isWaiting) {
            if (waitClock.getElapsedTime().asSeconds() > 1.0f) {
                resetPositions(true);
            }
            return;
        }

        // 🔥 STOP 최우선 처리
        if (stopRequested) {
            stopRequested = false;

            isPaused = true;

            playerSprite.setPosition(startPos);
            pFallback.setPosition(startPos);

            jumpBtn.setPosition({230.f, 370.f});
            btnText.setString("JUMP NEXT");
            btnText2.setString("COLLECT");

            updateBtnPos();
            return; // 🔥 이 프레임에서 crash 차단
        }

        if (isJumping) {
            jumpTime += 0.035f;

            float x = startPos.x + (sofaPos.x - startPos.x) * jumpTime;
            float y = startPos.y - 180 * std::sin(3.14159f * jumpTime);

            playerSprite.setPosition({x, y});
            pFallback.setPosition({x, y});

            if (jumpTime >= 1.0f) isJumping = false;
        }

        if (!isGrounded && !isJumping && !isCrashed && !isPaused) {
            currentMult += 0.015L;

            // 🔥 STOP 이후 crash 방지
            if (currentMult >= crashPoint) {
                isCrashed = true;

                statusText.setFillColor(sf::Color::Red);
                statusText.setString("You Lost!");

                auto st = statusText.getLocalBounds();
                statusText.setOrigin({st.size.x/2.f, st.size.y/2.f});
                statusText.setPosition({400.f, 150.f});
            }
        }

        if (isCrashed) {
            playerSprite.move({0, 10});
            pFallback.move({0, 10});

            if (playerSprite.getPosition().y > 500) {
                if (!isWaiting) {
                    isWaiting = true;
                    waitClock.restart();
                }
            }
        }

        long double dWin = isCrashed ? 0.0L : (accumulatedWin * currentMult);

        totalText.setString(formatMoney(dWin));
        totalText.setPosition({playerSprite.getPosition().x - 40.f,
                               playerSprite.getPosition().y - 100.f});

        currentText.setString(std::to_string(currentMult).substr(0, 4) + "x");
        currentText.setPosition({sofaPos.x - 30.f, sofaPos.y + 40.f});

        balanceText.setString("Balance: " + formatMoney(balance));

        levelText.setString("LEVEL " + std::to_string(level));
        auto lt = levelText.getLocalBounds();
        levelText.setOrigin({lt.size.x/2.f, lt.size.y/2.f});
        levelText.setPosition({450.f, 80.f});
    }

    void render() {
        window.clear(sf::Color(230, 230, 230));

        if (sLoaded) window.draw(sofaSprite);
        else window.draw(sFallback);

        if (pLoaded) window.draw(playerSprite);
        else window.draw(pFallback);

        if (!isWaiting) {
            window.draw(jumpBtn);
            window.draw(btnText);

            if (isPaused) {
                window.draw(collectBtn);
                window.draw(btnText2);
            }
        }

        window.draw(totalText);
        window.draw(currentText);
        window.draw(balanceText);
        window.draw(statusText);
        window.draw(levelText);

        window.display();
    }
};

int main() {
#ifdef __APPLE__
    char path[1024];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) == 0) {
        char* dir = dirname(path);
        chdir(dir);
    }
#endif

    Game game;

    while (game.window.isOpen()) {
        game.handleInput();
        game.update();
        game.render();
    }

    return 0;
}
