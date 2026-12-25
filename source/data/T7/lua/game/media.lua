do
  local function row_mentions(row, words)
    if type(row) ~= "table" then
      return false
    end
    for _, holder in ipairs({ row.models, row.properties, row }) do
      if type(holder) == "table" then
        for _, value in pairs(holder) do
          if type(value) == "string" then
            local upper = string.upper(value)
            for _, word in ipairs(words) do
              if string.find(upper, word, 1, true) ~= nil then
                return true
              end
            end
          end
        end
      end
    end
    return false
  end

  local function drop_rows(rows, words)
    for index = #rows, 1, -1 do
      if row_mentions(rows[index], words) then
        table.remove(rows, index)
      end
    end
  end

  local hooks = list_hooks()
  for _, name in ipairs({ "PaintjobOptionsButtonList", "GunsmithOptionsButtonList", "EmblemOptionsButtonList" }) do
    if hooks[name] == nil then
      hooks[name] = function(rows)
        drop_rows(rows, { "PUBLISH" })
      end
    end
  end
  for _, name in ipairs({ "MediaManagerTabs", "MediaManagerQuotaList" }) do
    if hooks[name] == nil then
      hooks[name] = function(rows)
        drop_rows(rows, { "SCREENSHOT", "CLIP" })
      end
    end
  end
end
