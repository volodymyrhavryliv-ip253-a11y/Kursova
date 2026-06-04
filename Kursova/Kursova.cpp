#include <algorithm>
#include <clocale>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

void nalashtuvatyVyvid() {
#ifdef _WIN32
    system("chcp 1251 > nul");
    SetConsoleOutputCP(1251);
    SetConsoleCP(1251);
#endif
    std::setlocale(LC_ALL, "");
}

class SubscriptionException : public std::exception {
private:
    std::string message;
    int code;

public:
    SubscriptionException(const std::string& msg, int errCode)
        : message(msg), code(errCode) {
    }

    const char* what() const noexcept override {
        return message.c_str();
    }

    int getCode() const {
        return code;
    }
};

class HardwareException : public SubscriptionException {
public:
    explicit HardwareException(const std::string& msg)
        : SubscriptionException(msg, 1001) {
    }
};

class ExpiredSubscriptionException : public SubscriptionException {
public:
    explicit ExpiredSubscriptionException(const std::string& msg)
        : SubscriptionException(msg, 1002) {
    }
};

class AccessDeniedException : public SubscriptionException {
public:
    explicit AccessDeniedException(const std::string& msg)
        : SubscriptionException(msg, 1003) {
    }
};

class Battery {
private:
    double charge;
    double maxCharge;
    std::string type;

public:
    Battery(double maxChargeValue, const std::string& batteryType)
        : charge(maxChargeValue), maxCharge(maxChargeValue), type(batteryType) {
    }

    void discharge(double value) {
        charge = std::max(0.0, charge - value);
    }

    void recharge(double value) {
        charge = std::min(maxCharge, charge + value);
    }

    double percent() const {
        if (maxCharge <= 0.0) return 0.0;
        return charge / maxCharge * 100.0;
    }

    double voltage() const {
        return 3.0 + percent() / 100.0 * 1.2;
    }

    std::string status() const {
        std::ostringstream out;
        out << type << " | "
            << std::fixed << std::setprecision(1) << percent() << "% | "
            << std::fixed << std::setprecision(2) << voltage() << "V";
        return out.str();
    }
};

class Device {
protected:
    std::string id;
    std::string model;
    Battery battery;
    bool enabled;
    bool alarm;
    std::string lastStatus;
    double powerConsumption;

    void checkBattery() const {
        if (battery.percent() < 15.0) {
            throw HardwareException("Критично низький заряд батареї [" + id + "]");
        }
    }

public:
    Device(const std::string& deviceId,
        const std::string& deviceModel,
        double maxBattery,
        const std::string& batteryType,
        double power)
        : id(deviceId),
        model(deviceModel),
        battery(maxBattery, batteryType),
        enabled(true),
        alarm(false),
        lastStatus("Готово"),
        powerConsumption(power) {
    }

    virtual ~Device() = default;

    virtual void update() = 0;
    virtual std::string status() const = 0;

    std::string getId() const { return id; }
    std::string getModel() const { return model; }
    Battery& getBattery() { return battery; }
    const Battery& getBattery() const { return battery; }
    bool hasAlarm() const { return alarm; }
    double getPowerConsumption() const { return powerConsumption; }

    void resetAlarm() {
        alarm = false;
        lastStatus = "Тривогу скинуто";
    }

    void turnOn() {
        enabled = true;
        lastStatus = "Увімкнено";
    }

    void turnOff() {
        enabled = false;
        lastStatus = "Вимкнено";
    }
};

class GymSubscription : public Device {
private:
    std::string clientName;
    int lessonsLeft;
    int maxLessons;

public:
    GymSubscription(const std::string& deviceId,
        const std::string& client,
        int lessons)
        : Device(deviceId, "GYM-CARD-v3", 200.0, "CR2032", 0.05),
        clientName(client),
        lessonsLeft(lessons),
        maxLessons(lessons) {
    }

    void update() override {
        if (!enabled) return;
        checkBattery();
        battery.discharge(0.5);

        if (lessonsLeft <= 0) {
            alarm = true;
            lastStatus = "Абонемент вичерпано";
            throw ExpiredSubscriptionException("Абонемент клієнта '" + clientName + "' вичерпано");
        }

        if (rand() % 10 < 7) {
            lessonsLeft--;
            lastStatus = "Прохід дозволено, залишилось занять: " + std::to_string(lessonsLeft);
        }
        else {
            lastStatus = "Очікування";
        }

        if (lessonsLeft == 0) {
            alarm = true;
            throw ExpiredSubscriptionException("Клієнт '" + clientName + "' використав останнє заняття");
        }
    }

    std::string status() const override {
        std::ostringstream out;
        out << "[ЗАЛ] " << clientName
            << " | Заняття: " << lessonsLeft << "/" << maxLessons
            << " | " << lastStatus
            << " | Бат: " << std::fixed << std::setprecision(0) << battery.percent() << "%";
        return out.str();
    }
};

class PoolSubscription : public Device {
private:
    std::string clientName;
    int daysLeft;
    int maxDays;
    bool poolOpen;

public:
    PoolSubscription(const std::string& deviceId,
        const std::string& client,
        int days)
        : Device(deviceId, "POOL-CARD-v2", 180.0, "CR2025", 0.04),
        clientName(client),
        daysLeft(days),
        maxDays(days),
        poolOpen(true) {
    }

    void update() override {
        if (!enabled) return;
        checkBattery();
        battery.discharge(0.3);

        if (!poolOpen) {
            lastStatus = "Басейн зачинено";
            return;
        }

        if (daysLeft <= 0) {
            alarm = true;
            lastStatus = "Термін дії вичерпано";
            throw ExpiredSubscriptionException("Абонемент у басейн клієнта '" + clientName + "' прострочено");
        }

        if (rand() % 100 < 40) {
            daysLeft--;
            lastStatus = "Доступ надано, залишилось днів: " + std::to_string(daysLeft);
        }
        else {
            lastStatus = "Черговий скан";
        }
    }

    std::string status() const override {
        std::ostringstream out;
        out << "[БАС] " << clientName
            << " | Дні: " << daysLeft << "/" << maxDays
            << " | " << lastStatus
            << " | Бат: " << std::fixed << std::setprecision(0) << battery.percent() << "%";
        return out.str();
    }
};

class SpaSubscription : public Device {
private:
    std::string clientName;
    int sessionsLeft;
    int maxSessions;
    bool vip;

public:
    SpaSubscription(const std::string& deviceId,
        const std::string& client,
        int sessions,
        bool vipStatus)
        : Device(deviceId, "SPA-CARD-PREM", 250.0, "CR2032", 0.06),
        clientName(client),
        sessionsLeft(sessions),
        maxSessions(sessions),
        vip(vipStatus) {
    }

    void update() override {
        if (!enabled) return;
        checkBattery();
        battery.discharge(0.4);

        if (sessionsLeft <= 0) {
            alarm = true;
            lastStatus = "SPA-сесії вичерпано";
            throw ExpiredSubscriptionException("SPA-абонемент клієнта '" + clientName + "' вичерпано");
        }

        if (rand() % 10 < 3) {
            sessionsLeft--;
            lastStatus = std::string(vip ? "VIP-сесія розпочата" : "Сесія розпочата") +
                ", залишок: " + std::to_string(sessionsLeft);
        }
        else {
            lastStatus = "Режим очікування";
        }
    }

    std::string status() const override {
        std::ostringstream out;
        out << "[SPA] " << clientName
            << " | " << (vip ? "VIP" : "STANDARD")
            << " | Сесії: " << sessionsLeft << "/" << maxSessions
            << " | " << lastStatus
            << " | Бат: " << std::fixed << std::setprecision(0) << battery.percent() << "%";
        return out.str();
    }
};

class GateController : public Device {
private:
    std::string gateName;
    int passes;
    int denials;
    bool blocked;

public:
    GateController(const std::string& deviceId, const std::string& name)
        : Device(deviceId, "GATE-CTRL-X500", 5000.0, "Li-Ion-Industrial", 2.5),
        gateName(name),
        passes(0),
        denials(0),
        blocked(false) {
    }

    void update() override {
        if (!enabled) return;
        checkBattery();
        battery.discharge(1.5);

        int event = rand() % 20;
        if (event == 0) {
            alarm = true;
            blocked = true;
            lastStatus = "Заклинювання турнікета";
            throw HardwareException("Турнікет '" + gateName + "' заклинило");
        }

        if (event < 4) {
            denials++;
            lastStatus = "Картку відхилено";
        }
        else {
            passes++;
            lastStatus = "Прохід дозволено #" + std::to_string(passes);
        }
    }

    std::string status() const override {
        std::ostringstream out;
        out << "[ТУРН] " << gateName
            << " | Проходів: " << passes
            << " | Відмов: " << denials
            << " | " << lastStatus
            << " | " << (blocked ? "ЗАБЛОК" : "ОК");
        return out.str();
    }
};

class ZoneController : public Device {
private:
    std::string zoneName;
    std::string zoneType;
    bool strictMode;
    int allowed;
    int denied;

public:
    ZoneController(const std::string& deviceId,
        const std::string& name,
        const std::string& type)
        : Device(deviceId, "ZONE-VALID-Z200", 5000.0, "Li-Ion-Industrial", 2.0),
        zoneName(name),
        zoneType(type),
        strictMode(false),
        allowed(0),
        denied(0) {
    }

    void setStrictMode(bool value) {
        strictMode = value;
    }

    void update() override {
        if (!enabled) return;
        checkBattery();
        battery.discharge(1.0);

        int event = rand() % 15;
        if (event == 0 && strictMode) {
            denied++;
            alarm = true;
            lastStatus = "Несанкціонований доступ заблоковано";
            throw AccessDeniedException("Несанкціонований доступ до зони '" + zoneName + "'");
        }

        if (event < 3) {
            denied++;
            lastStatus = "Доступ відхилено";
        }
        else {
            allowed++;
            lastStatus = "Доступ до зони дозволено";
        }
    }

    std::string status() const override {
        std::ostringstream out;
        out << "[ЗОНА] " << zoneName << " [" << zoneType << "]"
            << " | Допуск: " << allowed
            << " | Відмов: " << denied
            << " | " << lastStatus
            << " | Суворий: " << (strictMode ? "ТАК" : "НІ");
        return out.str();
    }
};

class EventLogger {
private:
    std::ofstream file;

    std::string now() const {
        time_t t = time(nullptr);
        char buffer[32];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&t));
        return buffer;
    }

public:
    explicit EventLogger(const std::string& path) {
        file.open(path, std::ios::app);
        if (file.is_open()) {
            file << "\n=== СЕСІЯ РОЗПОЧАТА: " << now() << " ===\n";
        }
    }

    ~EventLogger() {
        if (file.is_open()) {
            file << "=== СЕСІЯ ЗАВЕРШЕНА: " << now() << " ===\n";
        }
    }

    void write(const std::string& type, const std::string& message) {
        if (!file.is_open()) return;
        file << "[" << now() << "][" << type << "] " << message << "\n";
        file.flush();
    }
};

enum class UserMode {
    None,
    User,
    Admin
};

class UserSession {
private:
    struct UserData {
        std::string password;
        UserMode mode;
        int failedAttempts;
        bool blocked;
    };

    std::map<std::string, UserData> users;
    std::string currentLogin;
    UserMode currentMode;
    EventLogger& logger;

public:
    explicit UserSession(EventLogger& log)
        : currentMode(UserMode::None), logger(log) {
        users["manager"] = { "admin123", UserMode::Admin, 0, false };
        users["reception"] = { "pass456", UserMode::User, 0, false };
        users["operator"] = { "op789", UserMode::User, 0, false };
    }

    bool login(const std::string& user, const std::string& password) {
        auto it = users.find(user);
        if (it == users.end()) {
            logger.write("AUTH", "Невідомий користувач: " + user);
            return false;
        }

        UserData& data = it->second;
        if (data.blocked) {
            std::cout << "  [!] Обліковий запис заблоковано.\n";
            return false;
        }

        if (data.password != password) {
            data.failedAttempts++;
            logger.write("AUTH", "Невдала спроба входу: " + user);

            if (data.failedAttempts >= 3) {
                data.blocked = true;
                std::cout << "  [!] Обліковий запис заблоковано після 3 спроб.\n";
            }
            else {
                std::cout << "  [!] Невірний пароль. Спроб залишилось: "
                    << (3 - data.failedAttempts) << "\n";
            }
            return false;
        }

        data.failedAttempts = 0;
        currentLogin = user;
        currentMode = data.mode;
        logger.write("AUTH", "Успішний вхід: " + user);
        return true;
    }

    void logout() {
        if (!currentLogin.empty()) {
            logger.write("AUTH", "Вихід: " + currentLogin);
        }
        currentLogin.clear();
        currentMode = UserMode::None;
    }

    bool isAdmin() const {
        return currentMode == UserMode::Admin;
    }

    std::string loginName() const {
        return currentLogin;
    }
};

class SubscriptionHub {
private:
    std::vector<std::unique_ptr<Device>> devices;
    EventLogger logger;
    UserSession session;
    bool armed;

    void printFrame(const std::string& title, int width = 62) const {
        std::cout << "+" << std::string(width, '=') << "+\n";
        std::cout << "| " << title;
        int spaces = width - static_cast<int>(title.size()) - 1;
        if (spaces > 0) std::cout << std::string(spaces, ' ');
        std::cout << "|\n";
        std::cout << "+" << std::string(width, '=') << "+\n";
    }

    void printLine(int width = 62) const {
        std::cout << "+" << std::string(width, '-') << "+\n";
    }

    void waitEnter() const {
        std::cout << "\n  Натисніть ENTER для продовження...";
        std::cin.get();
    }

public:
    SubscriptionHub()
        : logger("subscription_log.txt"), session(logger), armed(false) {
        logger.write("SYS", "Систему ініціалізовано");
    }

    void addDevice(std::unique_ptr<Device> device) {
        logger.write("SYS", "Додано пристрій: " + device->getId());
        devices.push_back(std::move(device));
    }

    void removeDevice(const std::string& id) {
        auto it = std::find_if(devices.begin(), devices.end(),
            [&id](const std::unique_ptr<Device>& device) {
                return device->getId() == id;
            });

        if (it == devices.end()) {
            std::cout << "  [!] Пристрій не знайдено.\n";
            return;
        }

        logger.write("SYS", "Видалено пристрій: " + id);
        devices.erase(it);
        std::cout << "  [OK] Пристрій видалено.\n";
    }

    void updateAll() {
        int ok = 0;
        int errors = 0;

        for (auto& device : devices) {
            try {
                device->update();
                ok++;
            }
            catch (const SubscriptionException& e) {
                errors++;
                logger.write("ALERT", std::string(e.what()) + " | Код: " + std::to_string(e.getCode()));
            }
        }

        std::cout << "  [OK] Оновлено пристроїв: " << ok
            << " | Помилок: " << errors << "\n";
    }

    void showDevices() const {
        printFrame("ВІДОМІСТЬ СТАНУ ПРИСТРОЇВ", 88);
        std::cout << std::left
            << std::setw(14) << "| ID"
            << std::setw(18) << "| Модель"
            << std::setw(10) << "| Бат%"
            << std::setw(10) << "| Тривога"
            << "| Статус\n";
        std::cout << "+" << std::string(88, '-') << "+\n";

        for (const auto& device : devices) {
            std::string battery = std::to_string(static_cast<int>(device->getBattery().percent())) + "%";
            std::string status = device->status();
            if (status.size() > 55) status = status.substr(0, 55);

            std::cout << "| " << std::setw(12) << device->getId()
                << "| " << std::setw(16) << device->getModel()
                << "| " << std::setw(8) << battery
                << "| " << std::setw(8) << (device->hasAlarm() ? "ТАК" : "НІ")
                << "| " << status << "\n";
        }

        std::cout << "+" << std::string(88, '=') << "+\n";
        std::cout << "  Всього пристроїв: " << devices.size() << "\n";
    }

    void diagnostics() const {
        printFrame("ТЕХНІЧНА ДІАГНОСТИКА", 72);

        double totalPower = 0.0;
        int alarms = 0;
        int lowBattery = 0;

        for (const auto& device : devices) {
            totalPower += device->getPowerConsumption();
            if (device->hasAlarm()) alarms++;
            if (device->getBattery().percent() < 20.0) lowBattery++;

            std::cout << "  [" << std::setw(12) << std::left << device->getId() << "] "
                << device->getBattery().status() << "\n";
        }

        printLine(72);
        std::cout << "  Загальне споживання : " << std::fixed << std::setprecision(2)
            << totalPower << " Вт\n";
        std::cout << "  Активних тривог     : " << alarms << "\n";
        std::cout << "  Низький заряд       : " << lowBattery << "\n";
        printLine(72);
    }

    void simulate(int iterations) {
        std::cout << "\n  Запуск симуляції: " << iterations << " ітерацій\n";
        printLine();

        for (int i = 0; i < iterations; ++i) {
            updateAll();
        }

        printLine();
        logger.write("SYS", "Симуляцію завершено");
    }

    void armSystem() {
        armed = true;
        for (auto& device : devices) {
            ZoneController* zone = dynamic_cast<ZoneController*>(device.get());
            if (zone) zone->setStrictMode(true);
        }
        logger.write("SYS", "Систему поставлено на охорону");
        std::cout << "  [OK] Систему поставлено на охорону.\n";
    }

    void disarmSystem() {
        armed = false;
        for (auto& device : devices) {
            ZoneController* zone = dynamic_cast<ZoneController*>(device.get());
            if (zone) zone->setStrictMode(false);
        }
        logger.write("SYS", "Систему знято з охорони");
        std::cout << "  [OK] Систему знято з охорони.\n";
    }

    void adminMenu() {
        while (true) {
            std::cout << "\n";
            printFrame("МЕНЮ АДМІНІСТРАТОРА [" + session.loginName() + "]");
            std::cout << "  [1] Відомість про всі пристрої\n";
            std::cout << "  [2] Технічна діагностика\n";
            std::cout << "  [3] Симуляція\n";
            std::cout << "  [4] Оновити всі пристрої\n";
            std::cout << "  [5] Додати demo-абонемент\n";
            std::cout << "  [6] Видалити пристрій\n";
            std::cout << "  [7] Скинути тривогу\n";
            std::cout << "  [8] " << (armed ? "Зняти з охорони" : "Поставити на охорону") << "\n";
            std::cout << "  [0] Вийти\n";
            printLine();
            std::cout << "  Вибір: ";

            int choice;
            if (!(std::cin >> choice)) {
                std::cin.clear();
                std::cin.ignore(256, '\n');
                continue;
            }
            std::cin.ignore(256, '\n');

            if (choice == 0) break;
            if (choice == 1) { showDevices(); waitEnter(); }
            else if (choice == 2) { diagnostics(); waitEnter(); }
            else if (choice == 3) {
                std::cout << "  Кількість ітерацій: ";
                int count;
                std::cin >> count;
                std::cin.ignore(256, '\n');
                if (count > 0 && count <= 100) simulate(count);
                else std::cout << "  [!] Введіть число від 1 до 100.\n";
                waitEnter();
            }
            else if (choice == 4) { updateAll(); waitEnter(); }
            else if (choice == 5) {
                static int counter = 100;
                std::string newId = "DEMO-" + std::to_string(++counter);
                addDevice(std::make_unique<GymSubscription>(newId, "Демо-Клієнт", 10));
                std::cout << "  [OK] Додано пристрій: " << newId << "\n";
                waitEnter();
            }
            else if (choice == 6) {
                std::cout << "  Введіть ID: ";
                std::string id;
                std::getline(std::cin, id);
                removeDevice(id);
                waitEnter();
            }
            else if (choice == 7) {
                std::cout << "  Введіть ID: ";
                std::string id;
                std::getline(std::cin, id);
                bool found = false;

                for (auto& device : devices) {
                    if (device->getId() == id) {
                        device->resetAlarm();
                        found = true;
                        std::cout << "  [OK] Тривогу скинуто.\n";
                        break;
                    }
                }

                if (!found) std::cout << "  [!] Пристрій не знайдено.\n";
                waitEnter();
            }
            else if (choice == 8) {
                if (armed) disarmSystem();
                else armSystem();
                waitEnter();
            }
        }
    }

    void userMenu() {
        while (true) {
            std::cout << "\n";
            printFrame("МЕНЮ РЕЦЕПЦІОНІСТА [" + session.loginName() + "]");
            std::cout << "  [1] Переглянути стан пристроїв\n";
            std::cout << "  [2] Оновити всі пристрої\n";
            std::cout << "  [3] Запустити симуляцію на 5 ітерацій\n";
            std::cout << "  [0] Вийти\n";
            printLine();
            std::cout << "  Вибір: ";

            int choice;
            if (!(std::cin >> choice)) {
                std::cin.clear();
                std::cin.ignore(256, '\n');
                continue;
            }
            std::cin.ignore(256, '\n');

            if (choice == 0) break;
            if (choice == 1) { showDevices(); waitEnter(); }
            else if (choice == 2) { updateAll(); waitEnter(); }
            else if (choice == 3) { simulate(5); waitEnter(); }
        }
    }

    void mainMenu() {
        while (true) {
            std::cout << "\n\n";
            printFrame("FITNESS CENTER - SUBSCRIPTION MANAGEMENT SYSTEM v2.1");
            std::cout << "  [1] Вхід до системи\n";
            std::cout << "  [2] Демо-режим\n";
            std::cout << "  [0] Завершити роботу\n";
            printLine();
            std::cout << "  Вибір: ";

            int choice;
            if (!(std::cin >> choice)) {
                std::cin.clear();
                std::cin.ignore(256, '\n');
                continue;
            }
            std::cin.ignore(256, '\n');

            if (choice == 0) {
                std::cout << "\n  До побачення!\n";
                break;
            }

            if (choice == 1) {
                std::string login;
                std::string password;

                std::cout << "  Логін: ";
                std::getline(std::cin, login);
                std::cout << "  Пароль: ";
                std::getline(std::cin, password);

                if (session.login(login, password)) {
                    std::cout << "  [OK] Ласкаво просимо, " << login << "!\n";
                    if (session.isAdmin()) adminMenu();
                    else userMenu();
                    session.logout();
                }
                else {
                    std::cout << "  [!] Вхід не виконано.\n";
                }
            }
            else if (choice == 2) {
                simulate(3);
                showDevices();
                waitEnter();
            }
        }
    }
};

int main() {
    nalashtuvatyVyvid();
    srand(static_cast<unsigned int>(time(nullptr)));
    SubscriptionHub hub;

    hub.addDevice(std::make_unique<GateController>("GATE-MAIN", "Головний вхід"));
    hub.addDevice(std::make_unique<GateController>("GATE-SERV", "Службовий вхід"));
    hub.addDevice(std::make_unique<ZoneController>("ZONE-GYM", "Тренажерний зал", "GYM"));
    hub.addDevice(std::make_unique<ZoneController>("ZONE-POOL", "Басейн", "POOL"));
    hub.addDevice(std::make_unique<ZoneController>("ZONE-SPA", "SPA-комплекс", "VIP-SPA"));
    hub.addDevice(std::make_unique<ZoneController>("ZONE-VIP", "VIP-кімната", "VIP"));
    hub.addDevice(std::make_unique<GymSubscription>("GYM-001", "Іваненко Олег", 20));
    hub.addDevice(std::make_unique<GymSubscription>("GYM-002", "Петренко Марія", 15));
    hub.addDevice(std::make_unique<GymSubscription>("GYM-003", "Коваль Дмитро", 3));

    hub.addDevice(std::make_unique<PoolSubscription>("POOL-001", "Мороз Аліна", 30));
    hub.addDevice(std::make_unique<PoolSubscription>("POOL-002", "Бондар Сергій", 2));

    hub.addDevice(std::make_unique<SpaSubscription>("SPA-001", "Тимченко Вікторія", 10, true));
    hub.addDevice(std::make_unique<SpaSubscription>("SPA-002", "Яковенко Артем", 5, false));
    hub.addDevice(std::make_unique<SpaSubscription>("SPA-003", "Шевченко Ірина", 1, true));

    hub.mainMenu();
    return 0;
}