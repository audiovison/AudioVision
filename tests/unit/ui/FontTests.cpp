#include "MiniTest.hpp"
#include "av/ui/Font.hpp"
#include "av/ui/Ui.hpp"

using namespace av::ui;

AV_TEST("Text metrics: width and height scale with the text length and scale") {
    AV_CHECK_EQ(text_width(""), 0);
    AV_CHECK_EQ(text_width("A", 1), 5);
    AV_CHECK_EQ(text_width("AB", 1), 11); // 5 + 1 spacing + 5
    AV_CHECK_EQ(text_width("AB", 2), 22);
    AV_CHECK_EQ(text_height(1), 7);
    AV_CHECK_EQ(text_height(3), 21);
    AV_CHECK_EQ(text_width("A", 0), 5);    // scale below 1 is clamped to 1
    AV_CHECK_EQ(text_height(100), 7 * 16); // scale above 16 is clamped to 16
}

AV_TEST("Glyph rows match the designed letterforms") {
    AV_CHECK_EQ(int(glyph_row('A', 0)), 0x0E); // .###.
    AV_CHECK_EQ(int(glyph_row('A', 3)), 0x1F); // #####
    AV_CHECK_EQ(int(glyph_row('I', 0)), 0x0E);
    AV_CHECK_EQ(int(glyph_row('I', 1)), 0x04); // ..#..
    AV_CHECK_EQ(int(glyph_row('?', 0)), 0x0E);
    AV_CHECK_EQ(int(glyph_row('A', 7)), 0); // out of range row
    AV_CHECK_EQ(int(glyph_row('A', -1)), 0);
}

AV_TEST("Lowercase letters are separate glyphs from uppercase") {
    AV_CHECK(glyph_row('a', 2) != glyph_row('A', 2));
    AV_CHECK(glyph_row('a', 3) != glyph_row('A', 3));
}

AV_TEST("Every printable character except space has at least one lit pixel") {
    bool all_drawn = true;
    for (int code = 33; code <= 126; ++code) {
        bool any = false;
        for (int row = 0; row < 7; ++row) {
            any = any || glyph_row(static_cast<char>(code), row) != 0;
        }
        all_drawn = all_drawn && any;
    }
    AV_CHECK(all_drawn);
    AV_CHECK_EQ(int(glyph_row(' ', 3)), 0);
}

AV_TEST("Characters outside printable ASCII draw the fallback glyph") {
    const char high = static_cast<char>(200);
    const char control = static_cast<char>(0x01);
    for (int row = 0; row < 7; ++row) {
        AV_CHECK(glyph_row(high, row) == glyph_row('?', row));
        AV_CHECK(glyph_row(control, row) == glyph_row('?', row));
    }
}

AV_TEST("draw_text lights the expected pixels at scale 1") {
    Canvas canvas(32, 16);
    canvas.clear(Color::rgb(0, 0, 0));
    draw_text(canvas, Point{10, 4}, "I", Color::rgb(255, 255, 255), 1);
    // Row 0 of 'I' is .###. so columns 1..3 are lit on the first row.
    AV_CHECK(canvas.pixel(10, 4).r == 0);
    AV_CHECK(canvas.pixel(11, 4).r == 255);
    AV_CHECK(canvas.pixel(13, 4).r == 255);
    AV_CHECK(canvas.pixel(14, 4).r == 0);
    // Row 1 is ..#.. so only the centre column is lit.
    AV_CHECK(canvas.pixel(11, 5).r == 0);
    AV_CHECK(canvas.pixel(12, 5).r == 255);
}

AV_TEST("draw_text at scale 2 draws blocks of 2x2 pixels") {
    Canvas canvas(40, 30);
    canvas.clear(Color::rgb(0, 0, 0));
    draw_text(canvas, Point{0, 0}, "I", Color::rgb(255, 255, 255), 2);
    // Font pixel (1,0) becomes canvas pixels x 2..3, y 0..1.
    AV_CHECK(canvas.pixel(2, 0).r == 255);
    AV_CHECK(canvas.pixel(3, 1).r == 255);
    AV_CHECK(canvas.pixel(0, 0).r == 0);
    AV_CHECK(canvas.pixel(4, 0).r == 255);
    AV_CHECK(canvas.pixel(7, 0).r == 255);
    AV_CHECK(canvas.pixel(8, 0).r == 0);
    AV_CHECK(canvas.pixel(10, 0).r == 0);
}

AV_TEST("draw_text_centered places text in the middle of its box") {
    Canvas canvas(100, 60);
    canvas.clear(Color::rgb(0, 0, 0));
    draw_text_centered(canvas, Rect{0, 0, 100, 50}, "A", Color::rgb(255, 255, 255), 1);
    // Text is 5x7: x = floor((100-5)/2) = 47, y = floor((50-7)/2) = 21.
    AV_CHECK(canvas.pixel(47, 21).r == 0);
    AV_CHECK(canvas.pixel(48, 21).r == 255); // first lit pixel of A's top row
    AV_CHECK(canvas.pixel(48, 20).r == 0);
}

AV_TEST("Label and Button draw their text in the theme text colour") {
    Ui ui(200, 80);
    auto label = std::make_unique<Label>("I", 1);
    label->bounds = Rect{0, 0, 40, 10};
    ui.root().add_child(std::move(label));
    auto button = std::make_unique<Button>("I");
    button->bounds = Rect{0, 20, 100, 40};
    ui.root().add_child(std::move(button));

    Canvas canvas(200, 80);
    const Theme theme;
    ui.render(canvas, theme);

    int label_text_pixels = 0;
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 40; ++x) {
            if (canvas.pixel(x, y).r == theme.text.r && canvas.pixel(x, y).g == theme.text.g) {
                ++label_text_pixels;
            }
        }
    }
    AV_CHECK(label_text_pixels > 0);

    int button_text_pixels = 0;
    for (int y = 20; y < 60; ++y) {
        for (int x = 0; x < 100; ++x) {
            if (canvas.pixel(x, y).r == theme.text.r && canvas.pixel(x, y).g == theme.text.g) {
                ++button_text_pixels;
            }
        }
    }
    AV_CHECK(button_text_pixels > 0);
}

AV_TEST("Label set_text changes what is drawn") {
    Label label("A", 1);
    AV_CHECK(label.text() == "A");
    label.set_text("hello");
    AV_CHECK(label.text() == "hello");
    AV_CHECK_EQ(label.preferred.height, 7.0f);
}
