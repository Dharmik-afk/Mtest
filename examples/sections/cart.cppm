export module cart;

import std;

export namespace cart {

struct CartItem {
    std::string name;
    int unit_price_cents{};
    int quantity{1};
};

class ShoppingCart {
public:
    void add_item(std::string name, int unit_price_cents, int quantity = 1) {
        items_.push_back(CartItem{std::move(name), unit_price_cents, quantity});
    }

    void apply_discount_percent(int percent) noexcept {
        discount_percent_ = std::clamp(percent, 0, 100);
    }

    void clear() noexcept {
        items_.clear();
        discount_percent_ = 0;
    }

    std::size_t item_count() const noexcept { return items_.size(); }
    bool empty() const noexcept { return items_.empty(); }

    int total_cents() const noexcept {
        int raw = 0;
        for (const auto& item : items_) {
            raw += item.unit_price_cents * item.quantity;
        }
        return raw - (raw * discount_percent_) / 100;
    }

private:
    std::vector<CartItem> items_;
    int discount_percent_{0};
};

} // namespace cart
