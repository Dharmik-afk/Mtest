export module ledger;

import std;

export namespace ledger {

class Account {
public:
    explicit Account(int initial_cents = 0) : balance_cents_(initial_cents) {}

    void deposit(int cents) {
        if (cents <= 0) {
            throw std::invalid_argument("deposit must be positive");
        }
        balance_cents_ += cents;
        ++tx_count_;
    }

    void withdraw(int cents) {
        if (cents <= 0) {
            throw std::invalid_argument("withdrawal must be positive");
        }
        if (cents > balance_cents_) {
            throw std::runtime_error("insufficient funds");
        }
        balance_cents_ -= cents;
        ++tx_count_;
    }

    int balance_cents() const noexcept { return balance_cents_; }
    int tx_count() const noexcept { return tx_count_; }

private:
    int balance_cents_{0};
    int tx_count_{0};
};

} // namespace ledger
