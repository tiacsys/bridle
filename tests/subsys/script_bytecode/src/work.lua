local sum = 0

function main()
  local parts = {}
  for i = 1, 100 do
    sum = sum + i
    parts[#parts + 1] = tostring(i)
  end
  print("sum", sum, #table.concat(parts))
end
