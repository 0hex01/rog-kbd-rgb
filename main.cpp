#include "asus_aura.h"

#include <gtkmm.h>
#include <iostream>
#include <sstream>
#include <iomanip>

// ── Helpers ────────────────────────────────────────────────────────────────

static std::string rgb_to_hex(uint8_t r, uint8_t g, uint8_t b)
{
    std::ostringstream ss;
    ss << "#" << std::hex << std::uppercase << std::setfill('0')
       << std::setw(2) << (int)r
       << std::setw(2) << (int)g
       << std::setw(2) << (int)b;
    return ss.str();
}

static Gdk::RGBA make_rgba(uint8_t r, uint8_t g, uint8_t b)
{
    Gdk::RGBA c;
    c.set_rgba(r / 255.0, g / 255.0, b / 255.0, 1.0);
    return c;
}

// ── Main window ────────────────────────────────────────────────────────────

class RogKbdWindow : public Gtk::Window
{
public:
    RogKbdWindow();
    ~RogKbdWindow() override;

private:
    // Widgets
    Gtk::Box        m_vbox{Gtk::ORIENTATION_VERTICAL, 8};
    Gtk::Frame      m_frame_device{"Device"};
    Gtk::Box        m_box_device{Gtk::ORIENTATION_HORIZONTAL, 6};
    Gtk::Label      m_lbl_device;
    Gtk::Button     m_btn_reconnect{"Reconnect"};

    Gtk::Frame      m_frame_color{"Color"};
    Gtk::Box        m_box_color{Gtk::ORIENTATION_VERTICAL, 6};
    Gtk::ColorButton m_color_btn;

    // Preset color buttons
    Gtk::Frame      m_frame_presets{"Presets"};
    Gtk::FlowBox    m_flowbox_presets;

    Gtk::Frame      m_frame_mode{"Animation Mode"};
    Gtk::Box        m_box_mode{Gtk::ORIENTATION_VERTICAL, 4};
    Gtk::RadioButton m_radio_static{"Static"};
    Gtk::RadioButton m_radio_breathe{"Breathing"};
    Gtk::RadioButton m_radio_cycle{"Color Cycle"};
    Gtk::RadioButton m_radio_rainbow{"Rainbow"};

    Gtk::Frame      m_frame_speed{"Animation Speed"};
    Gtk::Box        m_box_speed{Gtk::ORIENTATION_HORIZONTAL, 6};
    Gtk::Scale      m_speed_scale{Gtk::ORIENTATION_HORIZONTAL};
    Gtk::Label      m_lbl_speed;

    Gtk::Frame      m_frame_bright{"Brightness"};
    Gtk::Box        m_box_bright{Gtk::ORIENTATION_HORIZONTAL, 6};
    Gtk::Scale      m_bright_scale{Gtk::ORIENTATION_HORIZONTAL};
    Gtk::Label      m_lbl_bright;

    Gtk::Separator  m_sep;
    Gtk::Box        m_box_buttons{Gtk::ORIENTATION_HORIZONTAL, 6};
    Gtk::Button     m_btn_apply{"Apply"};
    Gtk::Button     m_btn_off{"Turn Off"};
    Gtk::Label      m_lbl_status;

    // State
    AuraDevice      m_dev;

    // Methods
    void try_connect();
    void on_apply();
    void on_turn_off();
    void on_reconnect();
    void on_mode_changed();
    void on_speed_changed();
    void on_bright_changed();
    void set_status(const std::string& msg, bool ok = true);
    AuraMode current_mode() const;
    void add_preset(const std::string& name, uint8_t r, uint8_t g, uint8_t b);
};

// ── Construction ───────────────────────────────────────────────────────────

RogKbdWindow::RogKbdWindow()
{
    set_title("ROG Keyboard RGB");
    set_border_width(12);
    set_default_size(420, -1);
    set_resizable(false);

    // ── Device row
    m_lbl_device.set_xalign(0.0f);
    m_lbl_device.set_markup("<i>Not connected</i>");
    m_box_device.pack_start(m_lbl_device, true, true);
    m_box_device.pack_start(m_btn_reconnect, false, false);
    m_box_device.set_border_width(6);
    m_frame_device.add(m_box_device);

    // ── Color picker
    m_color_btn.set_rgba(make_rgba(255, 0, 0));
    m_color_btn.set_title("Choose keyboard color");
    m_color_btn.set_use_alpha(false);
    Gtk::Label* lbl_pick = Gtk::manage(new Gtk::Label("Primary Color"));
    lbl_pick->set_xalign(0.0f);
    m_box_color.pack_start(*lbl_pick);
    m_box_color.pack_start(m_color_btn);
    m_box_color.set_border_width(6);
    m_frame_color.add(m_box_color);

    // ── Preset colors
    m_flowbox_presets.set_border_width(6);
    m_flowbox_presets.set_min_children_per_line(5);
    m_flowbox_presets.set_max_children_per_line(10);
    m_flowbox_presets.set_selection_mode(Gtk::SELECTION_NONE);
    m_frame_presets.add(m_flowbox_presets);

    struct Preset { const char* name; uint8_t r, g, b; };
    static const Preset presets[] = {
        {"Red",     255,   0,   0},
        {"Orange",  255, 128,   0},
        {"Yellow",  255, 255,   0},
        {"Green",     0, 255,   0},
        {"Cyan",      0, 255, 255},
        {"Blue",      0,   0, 255},
        {"Purple",  128,   0, 255},
        {"Pink",    255,   0, 128},
        {"White",   255, 255, 255},
        {"Off",       0,   0,   0},
    };
    for (const auto& p : presets)
        add_preset(p.name, p.r, p.g, p.b);

    // ── Mode radio buttons
    Gtk::RadioButton::Group grp = m_radio_static.get_group();
    m_radio_breathe.set_group(grp);
    m_radio_cycle.set_group(grp);
    m_radio_rainbow.set_group(grp);
    m_radio_static.set_active(true);

    m_box_mode.pack_start(m_radio_static);
    m_box_mode.pack_start(m_radio_breathe);
    m_box_mode.pack_start(m_radio_cycle);
    m_box_mode.pack_start(m_radio_rainbow);
    m_box_mode.set_border_width(6);
    m_frame_mode.add(m_box_mode);

    // ── Speed slider (only relevant for animated modes)
    m_speed_scale.set_range(1, 255);
    m_speed_scale.set_value(0xEB);
    m_speed_scale.set_digits(0);
    m_speed_scale.set_draw_value(false);
    m_lbl_speed.set_text("235");
    m_lbl_speed.set_width_chars(4);
    m_box_speed.pack_start(m_speed_scale, true, true);
    m_box_speed.pack_start(m_lbl_speed, false, false);
    m_box_speed.set_border_width(6);
    m_frame_speed.add(m_box_speed);

    // ── Brightness slider (0-3 levels, mapped 0-100 for display)
    m_bright_scale.set_range(0, 3);
    m_bright_scale.set_value(3);
    m_bright_scale.set_digits(0);
    m_bright_scale.set_draw_value(false);
    m_bright_scale.add_mark(0, Gtk::POS_BOTTOM, "Off");
    m_bright_scale.add_mark(1, Gtk::POS_BOTTOM, "Low");
    m_bright_scale.add_mark(2, Gtk::POS_BOTTOM, "Med");
    m_bright_scale.add_mark(3, Gtk::POS_BOTTOM, "High");
    m_lbl_bright.set_text("High");
    m_lbl_bright.set_width_chars(5);
    m_box_bright.pack_start(m_bright_scale, true, true);
    m_box_bright.pack_start(m_lbl_bright, false, false);
    m_box_bright.set_border_width(6);
    m_frame_bright.add(m_box_bright);

    // ── Buttons row
    m_btn_apply.set_label("Apply");
    m_btn_apply.get_style_context()->add_class("suggested-action");
    m_btn_off.set_label("Turn Off");
    m_lbl_status.set_xalign(0.0f);
    m_lbl_status.set_markup("<i>Not connected</i>");
    m_box_buttons.pack_start(m_lbl_status, true, true);
    m_box_buttons.pack_end(m_btn_off, false, false);
    m_box_buttons.pack_end(m_btn_apply, false, false);

    // ── Assemble layout
    m_vbox.pack_start(m_frame_device, false, false);
    m_vbox.pack_start(m_frame_color, false, false);
    m_vbox.pack_start(m_frame_presets, false, false);
    m_vbox.pack_start(m_frame_mode, false, false);
    m_vbox.pack_start(m_frame_speed, false, false);
    m_vbox.pack_start(m_frame_bright, false, false);
    m_vbox.pack_start(m_sep, false, false);
    m_vbox.pack_start(m_box_buttons, false, false);
    add(m_vbox);

    // ── Signals
    m_btn_apply.signal_clicked().connect(sigc::mem_fun(*this, &RogKbdWindow::on_apply));
    m_btn_off.signal_clicked().connect(sigc::mem_fun(*this, &RogKbdWindow::on_turn_off));
    m_btn_reconnect.signal_clicked().connect(sigc::mem_fun(*this, &RogKbdWindow::on_reconnect));
    m_radio_static.signal_toggled().connect(sigc::mem_fun(*this, &RogKbdWindow::on_mode_changed));
    m_radio_breathe.signal_toggled().connect(sigc::mem_fun(*this, &RogKbdWindow::on_mode_changed));
    m_radio_cycle.signal_toggled().connect(sigc::mem_fun(*this, &RogKbdWindow::on_mode_changed));
    m_radio_rainbow.signal_toggled().connect(sigc::mem_fun(*this, &RogKbdWindow::on_mode_changed));
    m_speed_scale.signal_value_changed().connect(sigc::mem_fun(*this, &RogKbdWindow::on_speed_changed));
    m_bright_scale.signal_value_changed().connect(sigc::mem_fun(*this, &RogKbdWindow::on_bright_changed));

    show_all_children();
    on_mode_changed(); // set initial sensitivity

    // Try to open the device at startup
    try_connect();
}

RogKbdWindow::~RogKbdWindow()
{
    aura_close(m_dev);
}

// ── Helpers ────────────────────────────────────────────────────────────────

void RogKbdWindow::add_preset(const std::string& name, uint8_t r, uint8_t g, uint8_t b)
{
    // Draw a small colored button
    Gtk::Button* btn = Gtk::manage(new Gtk::Button());
    btn->set_tooltip_text(name);
    btn->set_size_request(32, 32);

    // Use CSS to paint the background
    Glib::RefPtr<Gtk::CssProvider> css = Gtk::CssProvider::create();
    std::string style =
        "button { background-image: none; background-color: " +
        rgb_to_hex(r, g, b) + "; "
        "border-radius: 4px; min-width: 28px; min-height: 28px; }";
    css->load_from_data(style);
    btn->get_style_context()->add_provider(css, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    btn->signal_clicked().connect([this, r, g, b]() {
        m_color_btn.set_rgba(make_rgba(r, g, b));
    });

    m_flowbox_presets.add(*btn);
}

void RogKbdWindow::try_connect()
{
    aura_close(m_dev);
    m_dev = aura_open();
    if (m_dev.is_open()) {
        aura_initialize(m_dev);
        std::ostringstream pid_ss;
        pid_ss << std::hex << std::uppercase << m_dev.pid;
        std::string label = m_dev.name.empty()
            ? "ASUS N-KEY (PID " + pid_ss.str() + ")"
            : m_dev.name;
        m_lbl_device.set_markup("<b>" + Glib::Markup::escape_text(label) + "</b>");
        set_status("Connected: " + label, true);
    } else {
        m_lbl_device.set_markup("<span color='red'>No ASUS keyboard found</span>");
        set_status("No device — check udev rules or run as root", false);
    }
}

void RogKbdWindow::set_status(const std::string& msg, bool ok)
{
    std::string color = ok ? "green" : "red";
    m_lbl_status.set_markup("<span color='" + color + "'>" + Glib::Markup::escape_text(msg) + "</span>");
}

AuraMode RogKbdWindow::current_mode() const
{
    if (m_radio_breathe.get_active())  return AuraMode::Breathing;
    if (m_radio_cycle.get_active())    return AuraMode::ColorCycle;
    if (m_radio_rainbow.get_active())  return AuraMode::Rainbow;
    return AuraMode::Static;
}

// ── Slots ──────────────────────────────────────────────────────────────────

void RogKbdWindow::on_apply()
{
    if (!m_dev.is_open()) {
        set_status("Not connected — click Reconnect", false);
        return;
    }

    Gdk::RGBA c = m_color_btn.get_rgba();
    uint8_t r = static_cast<uint8_t>(c.get_red()   * 255);
    uint8_t g = static_cast<uint8_t>(c.get_green() * 255);
    uint8_t b = static_cast<uint8_t>(c.get_blue()  * 255);

    AuraMode mode  = current_mode();
    uint8_t  speed = static_cast<uint8_t>(m_speed_scale.get_value());
    uint8_t  bright = static_cast<uint8_t>(m_bright_scale.get_value());

    bool ok = aura_apply_color(m_dev, mode, r, g, b, speed);
    if (ok) aura_apply_brightness(m_dev, bright);

    set_status(ok ? "Applied!" : "Write failed — try reconnecting", ok);
}

void RogKbdWindow::on_turn_off()
{
    if (!m_dev.is_open()) {
        set_status("Not connected — click Reconnect", false);
        return;
    }
    bool ok = aura_apply_color(m_dev, AuraMode::Static, 0, 0, 0);
    if (ok) aura_apply_brightness(m_dev, 0);
    set_status(ok ? "Keyboard off." : "Write failed", ok);
}

void RogKbdWindow::on_reconnect()
{
    try_connect();
}

void RogKbdWindow::on_mode_changed()
{
    AuraMode mode = current_mode();
    // Speed slider only useful for animated modes
    bool animated = (mode != AuraMode::Static);
    m_frame_speed.set_sensitive(animated);
    // Color picker not useful for color cycle / rainbow
    bool uses_color = (mode == AuraMode::Static || mode == AuraMode::Breathing);
    m_frame_color.set_sensitive(uses_color);
    m_frame_presets.set_sensitive(uses_color);
}

void RogKbdWindow::on_speed_changed()
{
    m_lbl_speed.set_text(std::to_string(static_cast<int>(m_speed_scale.get_value())));
}

void RogKbdWindow::on_bright_changed()
{
    static const char* labels[] = {"Off", "Low", "Med", "High"};
    int v = static_cast<int>(m_bright_scale.get_value());
    if (v >= 0 && v <= 3) m_lbl_bright.set_text(labels[v]);
}

// ── main ───────────────────────────────────────────────────────────────────

int main(int argc, char* argv[])
{
    auto app = Gtk::Application::create(argc, argv, "com.rog.kbdrgb");
    RogKbdWindow win;
    return app->run(win);
}
