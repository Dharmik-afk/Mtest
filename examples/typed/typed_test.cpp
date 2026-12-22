import mtest;
import ring_buffer;
import std;

using namespace mtest;

namespace {

using IntegralTypes = TypeList<int, unsigned int, long>;

template <typename T> T sample_value(int n) {
  if constexpr (std::is_same_v<T, std::string>) {
    return "item-" + std::to_string(n);
  } else {
    return static_cast<T>(n);
  }
}

const Suite typed_suite("typed_example", "[typed]", [] {
  typed<int, double, std::string>("ring buffer preserves FIFO order", "[fifo]",
                                  []<typename T>() {
                                    ring::RingBuffer<T, 3> buf;
                                    expect(buf.empty());
                                    expect_eq(buf.capacity(), 3uz);

                                    const T first = sample_value<T>(1);
                                    const T second = sample_value<T>(2);
                                    const T third = sample_value<T>(3);

                                    expect(buf.push(first));
                                    expect(buf.push(second));
                                    expect(buf.push(third));
                                    expect(buf.full());
                                    expect(!buf.push(sample_value<T>(4)));

                                    expect(buf.pop(), has_value(eq(first)));
                                    expect(buf.pop(), has_value(eq(second)));
                                    expect(buf.pop(), has_value(eq(third)));
                                    expect(!buf.pop().has_value());
                                  });

  typed<IntegralTypes>("ring buffer wraps cleanly across capacity", "[wrap]",
                       []<typename T>() {
                         ring::RingBuffer<T, 2> buf;
                         expect(buf.push(static_cast<T>(10)));
                         expect(buf.push(static_cast<T>(20)));
                         expect(buf.pop(), has_value(eq(static_cast<T>(10))));

                         expect(buf.push(static_cast<T>(30)));
                         expect_eq(buf.size(), 2uz);
                         expect(buf.pop(), has_value(eq(static_cast<T>(20))));
                         expect(buf.pop(), has_value(eq(static_cast<T>(30))));
                       });

  typed("type_name inspection via TypeList value", IntegralTypes{},
        []<typename T>() {
          expect(std::is_integral_v<T>);
          expect(!type_name<T>().empty());
        });
});

} // namespace
