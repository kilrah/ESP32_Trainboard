#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device
{
  public:

    lgfx::Panel_CVBS _panel_instance;

    LGFX(void)
    {
        { // Set up the display panel control.
            auto cfg = _panel_instance.config(); // Get the structure for display panel settings.

            // Set the output resolution;
            cfg.memory_width = 340; // Output resolution width
            cfg.memory_height = 260; // Output resolution height

            // Set the resolution to be used;
            cfg.panel_width = 330; // Actual width to be used (set the same value as memory_width or a value smaller than memory_width)
            cfg.panel_height = 250; // Actual height to be used (set the same value as memory_height or a value smaller than memory_height)

            // Set the display position offset;
            cfg.offset_x = 16; // Amount to shift the display position to the right (initial value 0)
            cfg.offset_y = 16; // Amount to shift the display position down (initial value 0)

            _panel_instance.config(cfg);

            // Usually, the same value is specified for memory_width and panel_width, and offset_x = 0 is used. ;
            // If you want to prevent the display at the edge of the screen from being hidden off-screen, set the panel_width value to a value smaller than memory_width, and adjust the left and right position with offset_x. ;
            // For example, if you set panel_width to a value 32 smaller than memory_width, setting offset_x to 16 will center the left and right positions. ;
            // Similarly, adjust the vertical directions (memory_height, panel_height, offset_y) as necessary. ;
        }
        {
            auto cfg = _panel_instance.config_detail();

            // Set the output signal type;
            // cfg.signal_type = cfg.signal_type_t::NTSC;
            //cfg.signal_type = cfg.signal_type_t::NTSC_J;
            cfg.signal_type = cfg.signal_type_t::PAL;
            // cfg.signal_type = cfg.signal_type_t::PAL_M;
            // cfg.signal_type = cfg.signal_type_t::PAL_N;

            // Set the output destination GPIO number;
            cfg.pin_dac = 25; // Only 25 or 26 can be selected because DAC is used;

            // Set PSRAM memory allocation;
            cfg.use_psram = 0; // 0=PSRAM not used / 1=PSRAM and SRAM used half at the same time / 2=PSRAM used entirely;

            // Set the amplitude strength of the output signal;
            cfg.output_level = 128; // Default value 128
            // *If the signal is attenuated due to reasons such as a protective resistor attached to the GPIO, increase the value.;
            // *M5StackCore2 has a protective resistor attached to the GPIO, so 200 is recommended.;

            // Set the amplitude strength of the chroma signal;
            cfg.chroma_level = 128; // Default value 128

            // Lowering the value decreases the saturation, and 0 makes it black and white. Increasing the value increases the saturation. ;
            // Set the priority of the task that reads PSRAM in the background;
            // cfg.task_priority = 25;
            // Select the CPU that will execute the task that reads PSRAM in the background (APP_CPU_NUM or PRO_CPU_NUM);
            // cfg.task_pinned_core = PRO_CPU_NUM;
            _panel_instance.config_detail(cfg);
        }
        setPanel(&_panel_instance);
    }
};
