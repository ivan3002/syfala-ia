
/************************************************************************
 ************************************************************************
    Syfala compilation flow
    Copyright (C) 2022 INSA-LYON, INRIA, GRAME-CNCM
---------------------------------------------------------------------
    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 ************************************************************************
 ************************************************************************/

#include <syfala/arm/audio.hpp>
#include <syfala/arm/gpio.hpp>
#include <syfala/arm/uart.hpp>
#include <syfala/arm/ip.hpp>
#include <syfala/arm/codecs/ADAU17xx.hpp>
#include <sleep.h>

using namespace Syfala::ARM;

int main(int argc, char* argv[])
{
    XSyfala x;
    UART::data uart;
    // UART & GPIO should be initialized first,
    // i.e. before outputing any information on leds & stdout.
    GPIO::initialize();
    UART::initialize(uart);
    // Wait for all peripherals to be initialized
    Status::waiting("[status] Initializing peripherals & modules");
    Audio::initialize();
    DSP::initialize(x);
    DSP::set_arm_ok(&x, true);
#if SYFALA_BOARD_PYNQ
    // PYNQ-Z2 (see PYNQ-Z2_PORT_CHANGES.md): the codec was configured above
    // without MCLK (the I2S clocks only start once arm_ok is set), so
    // configure it again now that the clocks are running.
    usleep(10000);
    if (Audio::Codecs::ADAU1761::initialize(IIC_ADAU1761_BUS, IIC_ADAU1761_SLAVE_ADDR_0) != XST_SUCCESS) {
        Status::warning("[audio] ADAU1761 re-initialization (after arm_ok) failed");
    } else {
        println("[audio] ADAU1761 re-initialized with clocks running");
    }
#endif
    Status::ok("[status] Application ready, now running...");
    // main event loop:
    while (true) {
        // ...
    }
    return 0;
}
