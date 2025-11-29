
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
#include <stdexcept>
#include <iomanip>
#include <functional>

// ------------------------- Exceptions -------------------------
class BankingException : public std::exception {
    std::string msg;
public:
    BankingException(const std::string &m): msg(m) {}
    const char* what() const noexcept override { return msg.c_str(); }
};

class InsufficientFundsException : public BankingException {
public:
    InsufficientFundsException(const std::string &m): BankingException(m) {}
};

class AccountNotFoundException : public BankingException {
public:
    AccountNotFoundException(const std::string &m): BankingException(m) {}
};

// ------------------------- Forward declarations -------------------------
class Account;
class Transaction;

// ------------------------- Transaction -------------------------
class Transaction {
    int txnId;
    int accountId;
    double amount;
    std::string type; // "DEPOSIT" / "WITHDRAW"
    static int nextTxnId;
public:
    Transaction(int accId, double amt, const std::string &t) 
        : accountId(accId), amount(amt), type(t) {
        txnId = ++nextTxnId;
    }
    int getId() const { return txnId; }
    int getAccountId() const { return accountId; }
    double getAmount() const { return amount; }
    const std::string& getType() const { return type; }

    // Friend operator for printing (demonstrates friendship)
    friend std::ostream& operator<<(std::ostream &os, const Transaction &t) {
        os << "Txn#" << t.txnId << " Acc#" << t.accountId 
           << " " << t.type << " " << std::fixed << std::setprecision(2) << t.amount;
        return os;
    }
};
int Transaction::nextTxnId = 0;

// ------------------------- Account (abstract) -------------------------
class Account {
protected:
    int accountId;
    std::string ownerName;
    double balance;
    static int nextAccountId; // static member for ID generation
public:
    // Constructors (demonstrates overloaded constructors)
    Account() : accountId(++nextAccountId), ownerName("Unknown"), balance(0.0) {}
    Account(const std::string &owner, double bal) 
        : accountId(++nextAccountId), ownerName(owner), balance(bal) {}

    virtual ~Account() {}

    int getId() const { return accountId; }
    const std::string& getOwner() const { return ownerName; }
    double getBalance() const { return balance; }

    // Polymorphic behaviour: virtual methods to override in derived classes
    virtual void deposit(double amount) {
        if (amount <= 0) throw BankingException("Deposit amount must be positive");
        balance += amount;
    }
    virtual void withdraw(double amount) {
        if (amount <= 0) throw BankingException("Withdraw amount must be positive");
        if (balance < amount) throw InsufficientFundsException("Insufficient funds");
        balance -= amount;
    }

    // Operator overloading: shorthand e.g., acc + 50 => deposit 50
    Account& operator+(double amt) {
        deposit(amt);
        return *this;
    }

    // For printing (friend can be declared, but using virtual print here)
    virtual void print(std::ostream &os) const {
        os << "Account#" << accountId << " Owner: " << ownerName 
           << " Balance: " << std::fixed << std::setprecision(2) << balance;
    }

    friend std::ostream& operator<<(std::ostream &os, const Account &a) {
        a.print(os);
        return os;
    }
};
int Account::nextAccountId = 1000; // start from 1001

// ------------------------- SavingsAccount -------------------------
class SavingsAccount : public Account {
    double interestRate;
public:
    SavingsAccount(): Account(), interestRate(0.01) {}
    SavingsAccount(const std::string &owner, double bal, double rate = 0.01)
        : Account(owner, bal), interestRate(rate) {}

    void applyInterest() {
        balance += balance * interestRate;
    }

    void print(std::ostream &os) const override {
        os << "Savings ";
        Account::print(os);
        os << " Rate:" << interestRate;
    }
};

// ------------------------- CurrentAccount -------------------------
class CurrentAccount : public Account {
    double overdraftLimit;
public:
    CurrentAccount(): Account(), overdraftLimit(0.0) {}
    CurrentAccount(const std::string &owner, double bal, double od = 0.0)
        : Account(owner, bal), overdraftLimit(od) {}

    void withdraw(double amount) override {
        if (amount <= 0) throw BankingException("Withdraw amount must be positive");
        if (balance + overdraftLimit < amount) throw InsufficientFundsException("Exceeds overdraft");
        balance -= amount;
    }

    void print(std::ostream &os) const override {
        os << "Current ";
        Account::print(os);
        os << " OD:" << overdraftLimit;
    }
};

// ------------------------- LoanAccount -------------------------
class LoanAccount : public Account {
    double interest;
    double limit;
public:
    LoanAccount(): Account(), interest(0.05), limit(10000) {}
    LoanAccount(const std::string &owner, double bal, double rate, double lim)
        : Account(owner, bal), interest(rate), limit(lim) {}

    // Loans have negative balances representing what is owed.
    void withdraw(double amount) override {
        // In loan account, "withdraw" increases debt (makes balance more negative)
        if (amount <= 0) throw BankingException("Withdraw amount must be positive");
        if ( -(balance - amount) > limit ) throw InsufficientFundsException("Loan limit exceeded");
        balance -= amount;
    }

    void applyInterest() {
        balance -= (-balance) * interest; // interest increases debt
    }

    void print(std::ostream &os) const override {
        os << "Loan ";
        Account::print(os);
        os << " Int:" << interest << " Limit:" << limit;
    }
};

// ------------------------- Customer -------------------------
class Customer {
    int customerId;
    std::string name;
    std::vector<int> accountIds; // stores IDs of accounts owned
    static int nextCustomerId;
public:
    Customer(): customerId(++nextCustomerId), name("Unknown") {}
    Customer(const std::string &n): customerId(++nextCustomerId), name(n) {}

    void addAccount(int accId) { accountIds.push_back(accId); }

    int getId() const { return customerId; }
    const std::string& getName() const { return name; }
};
int Customer::nextCustomerId = 500;

// ------------------------- NotificationService (Function pointer) -------------------------
// Demonstrates function pointer usage for callbacks.
using NotifyFn = void(*)(const Transaction&);
class NotificationService {
    NotifyFn callback;
public:
    NotificationService(): callback(nullptr) {}
    void registerCallback(NotifyFn f) { callback = f; }
    void notify(const Transaction &t) {
        if (callback) callback(t);
    }
};

// ------------------------- Bank (manager) -------------------------
class Bank {
    std::unordered_map<int, Account*> accounts; // AccountID -> Account*
    std::vector<Transaction*> transactions;     // pointers to Transaction objects
    NotificationService notifier;
public:
    Bank() {}
    ~Bank() {
        // Memory management: delete everything allocated
        for (auto &p : accounts) delete p.second;
        for (auto t : transactions) delete t;
    }

    // Register a callback for transaction notifications
    void registerNotifier(NotifyFn f) { notifier.registerCallback(f); }

    // Create accounts (demonstrates overloading)
    Account* createAccount(const std::string &type, const std::string &owner, double bal=0.0) {
        Account *acc = nullptr;
        if (type == "savings") acc = new SavingsAccount(owner, bal);
        else if (type == "current") acc = new CurrentAccount(owner, bal, 500.0); // default OD
        else if (type == "loan") acc = new LoanAccount(owner, -bal, 0.05, 10000);
        else throw BankingException("Unknown account type");

        accounts[acc->getId()] = acc;
        return acc;
    }

    // Find account
    Account* getAccount(int accId) {
        auto it = accounts.find(accId);
        if (it == accounts.end()) throw AccountNotFoundException("Account not found");
        return it->second;
    }

    // Perform transaction with pointer usage and record Transaction
    void deposit(int accId, double amt) {
        Account *acc = getAccount(accId);
        acc->deposit(amt);
        Transaction *t = new Transaction(accId, amt, "DEPOSIT"); // allocated -> pushed to vector
        transactions.push_back(t);
        notifier.notify(*t);
    }

    void withdraw(int accId, double amt) {
        Account *acc = getAccount(accId);
        acc->withdraw(amt);
        Transaction *t = new Transaction(accId, amt, "WITHDRAW");
        transactions.push_back(t);
        notifier.notify(*t);
    }

    // Overloaded find: by owner name (simple linear search) and by id
    std::vector<Account*> findAccountsByOwner(const std::string &owner) {
        std::vector<Account*> res;
        for (auto &p : accounts) {
            if (p.second->getOwner() == owner) res.push_back(p.second);
        }
        return res;
    }

    Account* findAccountById(int id) {
        return getAccount(id);
    }

    // Print all accounts
    void printAllAccounts() {
        for (auto &p : accounts) {
            std::cout << *(p.second) << std::endl;
        }
    }

    // Print transactions
    void printTransactions() {
        for (auto t : transactions) {
            std::cout << *t << std::endl;
        }
    }
};

// ------------------------- Notification callback example -------------------------
void consoleNotifier(const Transaction &t) {
    std::cout << "[NOTIFY] " << t << std::endl;
}

// ------------------------- Main (demonstration) -------------------------
int main() {
    try {
        Bank bank;
        bank.registerNotifier(consoleNotifier);

        // Create accounts
        Account *a1 = bank.createAccount("savings", "Alice", 1000.0);
        Account *a2 = bank.createAccount("current", "Bob", 200.0);
        Account *a3 = bank.createAccount("loan", "Charlie", 500.0);

        std::cout << "Initial accounts:" << std::endl;
        bank.printAllAccounts();
        std::cout << std::endl;

        // Demonstrate overloaded operator+: deposit via operator
        *a1 + 250.0; // deposit 250 using operator+
        std::cout << "After operator+ deposit to a1:" << std::endl << *a1 << std::endl << std::endl;

        // Perform transactions (showing pointer usage and transaction logging)
        bank.deposit(a2->getId(), 150.0);
        bank.withdraw(a2->getId(), 100.0);

        // Savings interest application (polymorphic logic specific to SavingsAccount)
        SavingsAccount *s = dynamic_cast<SavingsAccount*>(a1);
        if (s) s->applyInterest();

        // Loan withdraw (increase debt)
        bank.withdraw(a3->getId(), 1000.0);

        std::cout << std::endl << "Accounts after operations:" << std::endl;
        bank.printAllAccounts();
        std::cout << std::endl;

        std::cout << "Transactions recorded:" << std::endl;
        bank.printTransactions();

    } catch (const std::exception &ex) {
        std::cerr << "ERROR: " << ex.what() << std::endl;
    }

    return 0;
}
