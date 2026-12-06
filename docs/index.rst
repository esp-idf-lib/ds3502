ds3502: nonvolatile digital potentiometer
=========================================

 .. doxygenfile:: ds3502.h

The DS3502 is a single 10 kOhm digital potentiometer with 127 resistors
between ``RH`` and ``RL``. The wiper position is a 7-bit value: ``0``
connects ``RW`` to ``RL``, ``127`` connects it to ``RH``, and the ratio in
between is ``pos / 127``. In a voltage divider the output is
``V_RW = V_RL + WR / 127 * (V_RH - V_RL)``.

The chip runs from 2.5 to 5.5 V and up to 400 kHz on the bus. The
potentiometer terminals are independent of the logic supply and can sit
between -0.3 and +15.5 V; the wiper handles at most 1 mA and has about
5 kOhm of its own resistance at the top of the range.

Addresses
---------

The address is selected by the ``A0`` and ``A1`` pins:

.. list-table::
   :header-rows: 1

   * - Address
     - ``A1``
     - ``A0``
   * - ``0x28``
     - GND
     - GND
   * - ``0x29``
     - GND
     - VCC
   * - ``0x2a``
     - VCC
     - GND
   * - ``0x2b``
     - VCC
     - VCC

The wiper register and the EEPROM
---------------------------------

Register ``0x00`` is the wiper register, register ``0x02`` is the control
register with a single MODE bit. With MODE = 0 a write to ``0x00`` updates
both the wiper register and the EEPROM, and the stored value is loaded into
the wiper at power-up, a few milliseconds after the supply crosses the recall
threshold. The factory default is ``0x40``, the middle of the range. With
MODE = 1 a write to ``0x00`` updates the wiper register only.

The control register powers up as ``0x00``, so the chip starts in MODE = 0 and
a plain write would wear the EEPROM out. ``ds3502_init()`` sets MODE = 1 for
that reason and has to be called before the first ``ds3502_set()``.

``ds3502_set(&dev, pos, true)`` writes the position to the EEPROM: it switches
to MODE = 0, writes ``0x00``, waits for the cycle and switches back. The
EEPROM cycle starts at the STOP condition, takes 10 ms typically and 20 ms at
most, and the chip does not acknowledge its address while it is running, so
the driver waits 25 ms rather than polling. The EEPROM is rated for 50 000
writes at +70 °C and 200 000 at +25 °C; writes in MODE = 1 do not count.

Only the wiper register can be read. The stored EEPROM value cannot be read
back without moving the wiper, so there is no getter for it.
