-- .luacheckrc — Lua lint config for PSP-latro
-- LuaJIT std, Balatro globals

std = "luajit"

globals = {
  "G",
  "Object",
  "Controller",
  "Sprite",
  "SOURCES",
  "boot_timer",
  "DisplayInfo",
  "get_compressed",
  "STR_UNPACK",
}

ignore = {
  "212",   -- unused argument
  "213",   -- unused loop variable
}

max_line_length = 120
