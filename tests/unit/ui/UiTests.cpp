#include "MiniTest.hpp"
#include "av/ui/Layout.hpp"
#include "av/ui/Png.hpp"
#include "av/ui/Ui.hpp"

#include <cmath>
#include <limits>
#include <string>

using namespace av::ui;

namespace {

PointerEvent down(float x, float y) {
    return PointerEvent{PointerAction::Down, Point{x, y}};
}
PointerEvent move(float x, float y) {
    return PointerEvent{PointerAction::Move, Point{x, y}};
}
PointerEvent up(float x, float y) {
    return PointerEvent{PointerAction::Up, Point{x, y}};
}

bool near(float a, float b, float eps = 1e-4f) {
    return std::fabs(a - b) <= eps;
}

} // namespace

AV_TEST("Rect contains uses half-open edges and intersect clips") {
    const Rect r{10, 10, 20, 20};
    AV_CHECK(r.contains(Point{10, 10}));
    AV_CHECK(!r.contains(Point{30, 10}));
    AV_CHECK(!r.contains(Point{10, 30}));
    const Rect clipped = r.intersect(Rect{25, 0, 100, 100});
    AV_CHECK(near(clipped.x, 25) && near(clipped.width, 5));
    AV_CHECK(r.intersect(Rect{100, 100, 5, 5}).empty());
}

AV_TEST("Canvas fill is clipped and out-of-range reads are safe") {
    Canvas canvas(10, 10);
    canvas.clear(Color::rgb(0, 0, 0));
    canvas.fill_rect(Rect{-5, -5, 10, 10}, Color::rgb(255, 0, 0));
    AV_CHECK(canvas.pixel(0, 0).r == 255);
    AV_CHECK(canvas.pixel(4, 4).r == 255);
    AV_CHECK(canvas.pixel(5, 5).r == 0);
    AV_CHECK(canvas.pixel(-1, 0).a == 0);
    AV_CHECK(canvas.pixel(10, 10).a == 0);
}

AV_TEST("Canvas blends semi-transparent colour over existing pixels") {
    Canvas canvas(2, 2);
    canvas.clear(Color::rgb(0, 0, 0));
    canvas.fill_rect(Rect{0, 0, 2, 2}, Color{255, 255, 255, 128});
    const Color p = canvas.pixel(1, 1);
    AV_CHECK(p.r >= 127 && p.r <= 129);
    AV_CHECK(p.a == 255);
}

AV_TEST("Canvas outline draws the border and leaves the interior") {
    Canvas canvas(10, 10);
    canvas.clear(Color::rgb(0, 0, 0));
    canvas.outline_rect(Rect{0, 0, 10, 10}, 1.0f, Color::rgb(9, 9, 9));
    AV_CHECK(canvas.pixel(0, 5).r == 9);
    AV_CHECK(canvas.pixel(9, 5).r == 9);
    AV_CHECK(canvas.pixel(5, 0).r == 9);
    AV_CHECK(canvas.pixel(5, 5).r == 0);
}

AV_TEST("Canvas dimensions are clamped") {
    Canvas canvas(-4, 3);
    AV_CHECK_EQ(canvas.width(), 0);
    AV_CHECK_EQ(canvas.height(), 3);
    AV_CHECK_EQ(canvas.byte_size(), std::size_t{0});
}

AV_TEST("Column layout stacks visible children with padding and spacing") {
    Panel root(false);
    root.bounds = Rect{0, 0, 200, 300};
    auto a = std::make_unique<Button>("a");
    auto b = std::make_unique<Button>("b");
    auto hidden = std::make_unique<Button>("hidden");
    hidden->visible = false;
    root.add_child(std::move(a));
    root.add_child(std::move(hidden));
    root.add_child(std::move(b));
    layout_column(root, 10, 5);

    const auto& kids = root.children();
    AV_CHECK(near(kids[0]->bounds.x, 10) && near(kids[0]->bounds.y, 10));
    AV_CHECK(near(kids[0]->bounds.width, 180));
    AV_CHECK(near(kids[2]->bounds.y, 10 + kids[0]->preferred.height + 5));
}

AV_TEST("Row layout places children left to right") {
    Panel root(false);
    root.bounds = Rect{0, 0, 300, 100};
    auto a = std::make_unique<Meter>();
    auto b = std::make_unique<Meter>();
    root.add_child(std::move(a));
    root.add_child(std::move(b));
    layout_row(root, 0, 10);
    const auto& kids = root.children();
    AV_CHECK(near(kids[1]->bounds.x, kids[0]->preferred.width + 10));
    AV_CHECK(near(kids[0]->bounds.height, 100));
}

AV_TEST("Hit test returns the topmost visible widget") {
    Ui ui(200, 200);
    auto& bottom = ui.root().add_child(std::make_unique<Button>("bottom"));
    bottom.bounds = Rect{0, 0, 100, 100};
    auto& top = ui.root().add_child(std::make_unique<Button>("top"));
    top.bounds = Rect{50, 50, 100, 100};
    AV_CHECK(ui.root().hit_test(Point{60, 60}) == &top);
    AV_CHECK(ui.root().hit_test(Point{10, 10}) == &bottom);
    AV_CHECK(ui.root().hit_test(Point{199, 199}) == &ui.root());
    top.visible = false;
    AV_CHECK(ui.root().hit_test(Point{60, 60}) == &bottom);
}

AV_TEST("Button fires only when released over itself after a press") {
    Ui ui(200, 200);
    auto button = std::make_unique<Button>("ok");
    Button* b = button.get();
    b->bounds = Rect{10, 10, 80, 30};
    int clicks = 0;
    b->on_click = [&] { ++clicks; };
    ui.root().add_child(std::move(button));

    AV_CHECK(ui.dispatch(down(20, 20)));
    AV_CHECK(b->pressed());
    AV_CHECK(ui.dispatch(up(20, 20)));
    AV_CHECK_EQ(clicks, 1);
    AV_CHECK(!b->pressed());

    AV_CHECK(ui.dispatch(down(20, 20)));
    AV_CHECK(ui.dispatch(up(150, 150))); // released outside: no click
    AV_CHECK_EQ(clicks, 1);
}

AV_TEST("Slider sets its value from the pointer and clamps while dragging") {
    Ui ui(200, 200);
    auto slider = std::make_unique<Slider>();
    Slider* s = slider.get();
    s->bounds = Rect{0, 0, 200, 20};
    float last = -1.0f;
    s->on_change = [&](float v) { last = v; };
    ui.root().add_child(std::move(slider));

    AV_CHECK(ui.dispatch(down(50, 10)));
    AV_CHECK(near(s->value(), 0.25f));
    AV_CHECK(ui.dispatch(move(300, 10))); // dragged past the right edge
    AV_CHECK(near(s->value(), 1.0f));
    AV_CHECK(ui.dispatch(move(-100, 10)));
    AV_CHECK(near(s->value(), 0.0f));
    AV_CHECK(near(last, 0.0f));
    AV_CHECK(ui.dispatch(up(-100, 10)));
    AV_CHECK(!ui.dispatch(move(100, 10))); // no longer dragging
    AV_CHECK(near(s->value(), 0.0f));
}

AV_TEST("Slider set_value clamps and NaN becomes zero") {
    Slider s;
    s.set_value(2.0f);
    AV_CHECK(near(s.value(), 1.0f));
    s.set_value(std::numeric_limits<float>::quiet_NaN());
    AV_CHECK(near(s.value(), 0.0f));
}

AV_TEST("Toggle flips when released over it") {
    Ui ui(100, 100);
    auto toggle = std::make_unique<Toggle>();
    Toggle* t = toggle.get();
    t->bounds = Rect{0, 0, 40, 20};
    bool reported = false;
    t->on_change = [&](bool on) { reported = on; };
    ui.root().add_child(std::move(toggle));

    AV_CHECK(ui.dispatch(down(5, 5)));
    AV_CHECK(ui.dispatch(up(5, 5)));
    AV_CHECK(t->on());
    AV_CHECK(reported);
    AV_CHECK(ui.dispatch(down(5, 5)));
    AV_CHECK(ui.dispatch(up(90, 90))); // released outside: unchanged
    AV_CHECK(t->on());
}

AV_TEST("Meter maps -60 dB to 0, 0 dB to 1 and silence to 0") {
    AV_CHECK(near(Meter::normalized(1.0f), 1.0f));
    AV_CHECK(near(Meter::normalized(0.001f), 0.0f));     // -60 dB is the bottom of the scale
    AV_CHECK(near(Meter::normalized(0.0316228f), 0.5f)); // -30 dB is halfway
    AV_CHECK(near(Meter::normalized(0.0f), 0.0f));
    AV_CHECK(near(Meter::normalized(-1.0f), 0.0f));
    AV_CHECK(near(Meter::normalized(std::numeric_limits<float>::quiet_NaN()), 0.0f));
    AV_CHECK(near(Meter::normalized(10.0f), 1.0f)); // above 0 dB clips
    AV_CHECK(near(Meter::normalized(std::numeric_limits<float>::denorm_min()), 0.0f));
}

AV_TEST("Ui renders widgets into the canvas") {
    Ui ui(64, 32);
    auto meter = std::make_unique<Meter>();
    meter->bounds = Rect{0, 0, 64, 8};
    meter->set_level(1.0f);
    ui.root().add_child(std::move(meter));
    Canvas canvas(64, 32);
    ui.render(canvas, Theme{});
    const Theme theme;
    AV_CHECK(canvas.pixel(1, 3).g == theme.meter_high.g ||
             canvas.pixel(1, 3).g == theme.meter_low.g);
    AV_CHECK(canvas.pixel(10, 20).r ==
             theme.panel.r); // the root panel covers the cleared background
}

AV_TEST("PNG output has the signature, header fields and valid chunk checksums") {
    Canvas canvas(3, 2);
    canvas.clear(Color::rgb(10, 20, 30));
    const auto png = encode_png(canvas);
    AV_CHECK(png.size() > 8);
    AV_CHECK(png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G');
    // IHDR starts at byte 8: length(4) "IHDR"(4) width(4) height(4)
    AV_CHECK(png[12] == 'I' && png[13] == 'H' && png[14] == 'D' && png[15] == 'R');
    AV_CHECK(png[19] == 3);
    AV_CHECK(png[23] == 2);
    // The IEND chunk has a known CRC of 0xAE426082.
    const std::size_t n = png.size();
    AV_CHECK(png[n - 8] == 'I' && png[n - 7] == 'E' && png[n - 6] == 'N' && png[n - 5] == 'D');
    AV_CHECK(png[n - 4] == 0xAE && png[n - 3] == 0x42 && png[n - 2] == 0x60 && png[n - 1] == 0x82);
}

AV_TEST("Checksums match published test vectors") {
    const std::string fox = "The quick brown fox jumps over the lazy dog";
    AV_CHECK_EQ(crc32(reinterpret_cast<const std::uint8_t*>(fox.data()), fox.size()),
                std::uint32_t{0x414FA339});
    const std::string wiki = "Wikipedia";
    AV_CHECK_EQ(adler32(reinterpret_cast<const std::uint8_t*>(wiki.data()), wiki.size()),
                std::uint32_t{0x11E60398});
}

AV_TEST("Writing a PNG to an unwritable path reports IoError") {
    Canvas canvas(1, 1);
    const auto status = write_png("/nonexistent-directory-av/x.png", canvas);
    AV_CHECK(!status.ok());
    AV_CHECK(status.error().code == av::core::ErrorCode::IoError);
}

AV_TEST("Vertical slider: value 0 at the bottom, 1 at the top, drag maps to height") {
    av::ui::Slider slider(av::ui::Orientation::Vertical);
    slider.bounds = av::ui::Rect{10.0f, 20.0f, 24.0f, 100.0f};
    AV_CHECK(slider.preferred.width == 24.0f);
    slider.set_value(0.25f);
    AV_CHECK(slider.value() == 0.25f);

    // Press 20 px below the top edge (80 px above the bottom): value 0.8.
    av::ui::PointerEvent down{av::ui::PointerAction::Down, av::ui::Point{20.0f, 40.0f}};
    AV_CHECK(slider.on_pointer(down));
    AV_CHECK(std::fabs(slider.value() - 0.8f) < 1e-5f);

    // Dragging above the top clamps to 1.
    av::ui::PointerEvent move{av::ui::PointerAction::Move, av::ui::Point{20.0f, -50.0f}};
    AV_CHECK(slider.on_pointer(move));
    AV_CHECK(slider.value() == 1.0f);
    slider.on_pointer(
        av::ui::PointerEvent{av::ui::PointerAction::Up, av::ui::Point{20.0f, -50.0f}});

    // Without a press, moves do nothing.
    AV_CHECK(!slider.on_pointer(
        av::ui::PointerEvent{av::ui::PointerAction::Move, av::ui::Point{20.0f, 100.0f}}));
    AV_CHECK(slider.value() == 1.0f);
}
