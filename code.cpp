/*
 * =====================================================================
 *  VENDING MACHINE — Low-Level Design
 * =====================================================================
 *
 *  DESIGN PATTERN: State Pattern
 *
 *  The vending machine uses the State design pattern to manage its
 *  behavior across different stages of a transaction. Instead of
 *  using if-else chains to check the current state, each state is
 *  a separate class that defines what happens for every action.
 *  This keeps the code clean and makes adding new states easy
 *  (Open/Closed Principle).
 *
 *  STATES & TRANSITIONS:
 *
 *    ┌──────────────────┐
 *    │  PAYMENT_PENDING │ ◄──────────────────────────────┐
 *    │  (idle)          │                                 │
 *    └───────┬──────────┘                                 │
 *            │ insertMoney()                              │
 *            ▼                                            │
 *    ┌──────────────────┐    cancel()                     │
 *    │ PRODUCT_SELECTION│ ────────── refund ──────────────┤
 *    │ (money received) │    insufficient funds           │
 *    └───────┬──────────┘ ────────── refund ──────────────┤
 *            │ selectProduct()                            │
 *            ▼                                            │
 *    ┌──────────────────┐                                 │
 *    │   PROCESSING     │ ────── dispense + change ───────┤
 *    │ (dispensing)     │    change error                  │
 *    └──────────────────┘ ────────── refund ──────────────┘
 *
 *  CLASSES:
 *
 *    Product             — Value object holding name and price.
 *
 *    InventoryManager    — Tracks product catalog and stock quantities.
 *                          Supports add, check availability, reduce stock.
 *
 *    BalanceManager      — Tracks cash denominations inside the machine.
 *                          Uses greedy algorithm (largest denom first)
 *                          to calculate change. Works correctly for
 *                          standard currency denominations.
 *
 *    VendingMachineState — Abstract interface with four actions:
 *                          insertMoney, selectProduct, dispense, cancel.
 *                          Each concrete state implements all four —
 *                          valid ones do work, invalid ones throw.
 *
 *      PaymentPendingState   — Waiting for money. Only insertMoney valid.
 *      ProductSelectionState — Money received. selectProduct or cancel.
 *      ProcessingState       — Dispenses product and returns change.
 *
 *    VendingMachine      — Orchestrator. Holds inventory, cash register,
 *                          and a pointer to the current state. All public
 *                          API calls delegate to the current state.
 *
 *  KEY DECISIONS:
 *    - Lumpsum payment (single insertion, no accumulation)
 *    - One transaction at a time (no concurrency)
 *    - States are stateless → stored as global objects (no heap alloc)
 *    - Invalid operations throw runtime_error (fail loudly)
 *    - Greedy change algorithm (optimal for standard denominations)
 *
 * =====================================================================
 */

#include <iostream>
#include <string>
#include <map>
#include <stdexcept>
#include <algorithm>

using namespace std;

// ─────────────────────────────────────────────────────────────────────
//  Product
// ─────────────────────────────────────────────────────────────────────

class Product {
    string name_;
    int price_;

public:
    Product() : price_(0) {}
    Product(string name, int price) : name_(name), price_(price) {}

    string getName() const { return name_; }
    int getPrice() const { return price_; }
};

// ─────────────────────────────────────────────────────────────────────
//  InventoryManager
// ─────────────────────────────────────────────────────────────────────

class InventoryManager {
    map<string, Product> catalog_;
    map<string, int> stock_;

public:
    void addProduct(const Product& p, int qty) {
        catalog_[p.getName()] = p;
        stock_[p.getName()] += qty;
    }

    bool isAvailable(const string& name) {
        return stock_.count(name) && stock_[name] > 0;
    }

    Product getProduct(const string& name) {
        return catalog_.at(name);
    }

    void reduceStock(const string& name) {
        stock_[name]--;
    }

    void display() {
        cout << "\n--- Products ---\n";
        for (auto& [name, qty] : stock_) {
            if (qty > 0)
                cout << "  " << name << " | Rs." << catalog_[name].getPrice() << " | Qty:" << qty << "\n";
        }
    }
};

// ─────────────────────────────────────────────────────────────────────
//  BalanceManager — greedy change calculation
// ─────────────────────────────────────────────────────────────────────

class BalanceManager {
    map<int, int, greater<int>> cash_;

public:
    void addMoney(int denom, int count) {
        cash_[denom] += count;
    }

    void collectPayment(int amount) {
        cash_[amount]++;
    }

    void refund(int amount) {
        cash_[amount]--;
    }

    map<int, int> calculateChange(int amount) {
        map<int, int> change;
        auto temp = cash_;
        int remaining = amount;

        for (auto& [denom, available] : temp) {
            if (remaining <= 0) break;
            int used = min(remaining / denom, available);
            if (used > 0) {
                change[denom] = used;
                remaining -= denom * used;
            }
        }

        if (remaining > 0)
            throw runtime_error("Cannot make change");
        return change;
    }

    void dispenseChange(const map<int, int>& change) {
        for (auto& [d, c] : change)
            cash_[d] -= c;
    }
};

// ─────────────────────────────────────────────────────────────────────
//  Forward declarations
// ─────────────────────────────────────────────────────────────────────

class VendingMachine;

// ─────────────────────────────────────────────────────────────────────
//  VendingMachineState — abstract interface
// ─────────────────────────────────────────────────────────────────────

class VendingMachineState {
public:
    virtual void insertMoney(VendingMachine& vm, int amount) = 0;
    virtual void selectProduct(VendingMachine& vm, const string& name) = 0;
    virtual void dispense(VendingMachine& vm) = 0;
    virtual void cancel(VendingMachine& vm) = 0;
    virtual string name() = 0;
    virtual ~VendingMachineState() = default;
};

// ─────────────────────────────────────────────────────────────────────
//  Concrete state declarations
// ─────────────────────────────────────────────────────────────────────

class PaymentPendingState : public VendingMachineState {
public:
    void insertMoney(VendingMachine& vm, int amount) override;
    void selectProduct(VendingMachine&, const string&) override {
        throw runtime_error("Insert money first.");
    }
    void dispense(VendingMachine&) override {
        throw runtime_error("No payment received.");
    }
    void cancel(VendingMachine&) override {
        cout << "Nothing to cancel.\n";
    }
    string name() override { return "PAYMENT_PENDING"; }
};

class ProductSelectionState : public VendingMachineState {
public:
    void insertMoney(VendingMachine&, int) override {
        throw runtime_error("Already paid. Select a product or cancel.");
    }
    void selectProduct(VendingMachine& vm, const string& name) override;
    void dispense(VendingMachine&) override {
        throw runtime_error("Select a product first.");
    }
    void cancel(VendingMachine& vm) override;
    string name() override { return "PRODUCT_SELECTION"; }
};

class ProcessingState : public VendingMachineState {
public:
    void insertMoney(VendingMachine&, int) override {
        throw runtime_error("Transaction in progress.");
    }
    void selectProduct(VendingMachine&, const string&) override {
        throw runtime_error("Transaction in progress.");
    }
    void dispense(VendingMachine& vm) override;
    void cancel(VendingMachine&) override {
        throw runtime_error("Cannot cancel during dispensing.");
    }
    string name() override { return "PROCESSING"; }
};

// ─────────────────────────────────────────────────────────────────────
//  Global state instances (stateless, so safe to share)
// ─────────────────────────────────────────────────────────────────────

PaymentPendingState   PAYMENT_PENDING;
ProductSelectionState  PRODUCT_SELECTION;
ProcessingState        PROCESSING;

// ─────────────────────────────────────────────────────────────────────
//  VendingMachine — orchestrator
// ─────────────────────────────────────────────────────────────────────

class VendingMachine {
    InventoryManager inventory_;
    BalanceManager balance_;
    VendingMachineState* state_;

    int insertedAmount_ = 0;
    string selectedProduct_;

public:
    VendingMachine() : state_(&PAYMENT_PENDING) {}

    void insertMoney(int amount)          { state_->insertMoney(*this, amount); }
    void selectProduct(const string& name){ state_->selectProduct(*this, name); }
    void dispense()                       { state_->dispense(*this); }
    void cancel()                         { state_->cancel(*this); }

    void setState(VendingMachineState* s) {
        cout << "[" << state_->name() << " -> " << s->name() << "]\n";
        state_ = s;
    }

    InventoryManager& inventory() { return inventory_; }
    BalanceManager& balance()     { return balance_; }

    void setInsertedAmount(int a)     { insertedAmount_ = a; }
    int getInsertedAmount()           { return insertedAmount_; }
    void setSelectedProduct(string p) { selectedProduct_ = p; }
    string getSelectedProduct()       { return selectedProduct_; }

    void resetTransaction() {
        insertedAmount_ = 0;
        selectedProduct_ = "";
    }
};

// ─────────────────────────────────────────────────────────────────────
//  State implementations
// ─────────────────────────────────────────────────────────────────────

void PaymentPendingState::insertMoney(VendingMachine& vm, int amount) {
    if (amount <= 0) throw runtime_error("Invalid amount.");

    cout << "Rs." << amount << " inserted.\n";
    vm.setInsertedAmount(amount);
    vm.balance().collectPayment(amount);
    vm.inventory().display();
    vm.setState(&PRODUCT_SELECTION);
}

void ProductSelectionState::selectProduct(VendingMachine& vm, const string& productName) {
    if (!vm.inventory().isAvailable(productName)) {
        cout << productName << " is out of stock.\n";
        return;
    }

    Product product = vm.inventory().getProduct(productName);
    int paid = vm.getInsertedAmount();

    if (paid < product.getPrice()) {
        cout << "Insufficient funds. Need Rs." << product.getPrice()
             << ", have Rs." << paid << ". Refunding.\n";
        vm.balance().refund(paid);
        vm.resetTransaction();
        vm.setState(&PAYMENT_PENDING);
        return;
    }

    cout << productName << " selected (Rs." << product.getPrice() << ").\n";
    vm.setSelectedProduct(productName);
    vm.setState(&PROCESSING);
    vm.dispense();
}

void ProductSelectionState::cancel(VendingMachine& vm) {
    cout << "Cancelled. Refunding Rs." << vm.getInsertedAmount() << ".\n";
    vm.balance().refund(vm.getInsertedAmount());
    vm.resetTransaction();
    vm.setState(&PAYMENT_PENDING);
}

void ProcessingState::dispense(VendingMachine& vm) {
    Product product = vm.inventory().getProduct(vm.getSelectedProduct());
    int changeAmt = vm.getInsertedAmount() - product.getPrice();

    if (changeAmt > 0) {
        try {
            auto change = vm.balance().calculateChange(changeAmt);
            vm.balance().dispenseChange(change);
            cout << "Change: Rs." << changeAmt << " returned.\n";
        } catch (runtime_error& e) {
            cout << "Cannot make change. Refunding Rs." << vm.getInsertedAmount() << ".\n";
            vm.balance().refund(vm.getInsertedAmount());
            vm.resetTransaction();
            vm.setState(&PAYMENT_PENDING);
            return;
        }
    }

    vm.inventory().reduceStock(vm.getSelectedProduct());
    cout << vm.getSelectedProduct() << " dispensed!\n";
    vm.resetTransaction();
    vm.setState(&PAYMENT_PENDING);
}

// ─────────────────────────────────────────────────────────────────────
//  Demo
// ─────────────────────────────────────────────────────────────────────

int main() {
    VendingMachine vm;

    vm.inventory().addProduct(Product("Coke", 20), 5);
    vm.inventory().addProduct(Product("Pepsi", 15), 3);
    vm.inventory().addProduct(Product("Water", 10), 10);
    vm.inventory().addProduct(Product("Chips", 25), 2);

    vm.balance().addMoney(1, 10);
    vm.balance().addMoney(5, 10);
    vm.balance().addMoney(10, 5);

    cout << "=== Buy Coke with Rs.50 ===\n";
    vm.insertMoney(50);
    vm.selectProduct("Coke");

    cout << "\n=== Buy Chips with Rs.10 (insufficient) ===\n";
    vm.insertMoney(10);
    vm.selectProduct("Chips");

    cout << "\n=== Buy Water with exact Rs.10 ===\n";
    vm.insertMoney(10);
    vm.selectProduct("Water");

    cout << "\n=== Insert Rs.20 then cancel ===\n";
    vm.insertMoney(20);
    vm.cancel();

    cout << "\n=== Select without paying ===\n";
    try {
        vm.selectProduct("Pepsi");
    } catch (runtime_error& e) {
        cout << "Error: " << e.what() << "\n";
    }

    return 0;
}
