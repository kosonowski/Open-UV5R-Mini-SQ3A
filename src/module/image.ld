/* made by tools/mkapi.py from modules.def: do not edit: the whole app slot: core, system, modules (map.h). The rest of the slot stays 0xFF. */
SECTIONS {
  .core 0x01E00100 : { *core*.bin(.data) }
  .system 0x01E06000 : { *system*.bin(.data) }
  .m_weather 0x01E52000 : { *mod/weather.bin(.data) }
  .m_heard 0x01E52800 : { *mod/heard.bin(.data) }
  .m_sysinfo 0x01E53000 : { *mod/sysinfo.bin(.data) }
  .m_std_btinfo 0x01E54000 : { *mod/std_btinfo.bin(.data) }
  .m_std_btcps 0x01E54800 : { *mod/std_btcps.bin(.data) }
  .m_std_signal 0x01E5C000 : { *mod/std_signal.bin(.data) }
  .m_std_repeaters 0x01E5D000 : { *mod/std_repeaters.bin(.data) }
  .m_std_battery 0x01E65000 : { *mod/std_battery.bin(.data) }
  .m_taskman 0x01E66000 : { *mod/taskman.bin(.data) }
  .m_fmradio 0x01E67000 : { *mod/fmradio.bin(.data) }
  ASSERT(SIZEOF(.core) <= 0x5F00, "the core is too big")
  ASSERT(SIZEOF(.system) <= 0x4C000, "the system is too big: leave something out (features.mk)")
}
