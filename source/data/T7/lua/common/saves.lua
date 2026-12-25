do
  if rawget(_G, "CoDxSavesReady") ~= true then
    rawset(_G, "CoDxSavesReady", true)
    local slash = string.char(92)
    local function folder()
      local engine = rawget(_G, "Engine")
      if type(engine) ~= "table" or type(engine.DvarString) ~= "function" then
        return nil
      end
      local ok, value = pcall(engine.DvarString, nil, "codx_save_folder")
      if ok and type(value) == "string" and value ~= "" then
        return value
      end
      return nil
    end
    local function place(name)
      local root = folder()
      if type(name) ~= "string" or root == nil then
        return name
      end
      if string.sub(name, 1, #root) == root then
        return name
      end
      local flat = string.gsub(name, "^[%.]*[/" .. slash .. "]+", "")
      flat = string.gsub(flat, "^.*[/" .. slash .. "]saves[/" .. slash .. "]", "")
      flat = string.gsub(flat, "[/" .. slash .. ":]", "_")
      return root .. flat
    end
    local function wrap(lib)
      if type(lib) ~= "table" or rawget(lib, "CoDxOpen") ~= nil then
        return lib
      end
      local open = rawget(lib, "open")
      local lines = rawget(lib, "lines")
      if type(open) == "function" then
        rawset(lib, "CoDxOpen", open)
        rawset(lib, "open", function(name, mode)
          return open(place(name), mode)
        end)
      end
      if type(lines) == "function" then
        rawset(lib, "lines", function(name, ...)
          if name == nil then
            return lines()
          end
          return lines(place(name), ...)
        end)
      end
      return lib
    end
    wrap(rawget(_G, "io"))
    local function open_file(name, mode)
      local lib = rawget(_G, "io")
      local open = type(lib) == "table" and rawget(lib, "CoDxOpen") or nil
      if type(open) ~= "function" then
        return nil
      end
      return open(place(name), mode)
    end
    if rawget(_G, "FileIO") == nil then
      rawset(_G, "FileIO", {
        FileExists = function(name)
          local file = open_file(name, "rb")
          if file == nil then
            return false
          end
          file:close()
          return true
        end,
        ReadFile = function(name)
          local file = open_file(name, "rb")
          if file == nil then
            return nil
          end
          local text = file:read("*a")
          file:close()
          return text
        end,
        WriteFile = function(name, text, append)
          local file = open_file(name, (append == true or append == "true") and "ab" or "wb")
          if file == nil then
            return false
          end
          file:write(tostring(text or ""))
          file:close()
          return true
        end,
      })
    end
    local real = rawget(_G, "require")
    if type(real) == "function" then
      rawset(_G, "require", function(name, ...)
        if name == "io" then
          local ok, lib = pcall(real, name, ...)
          if not ok or type(lib) ~= "table" then
            lib = rawget(_G, "io")
          end
          return wrap(lib)
        end
        return real(name, ...)
      end)
    end
  end
end
