import os
import sys
import string 


command = "readelf -x " + sys.argv[1] + " " + sys.argv[2]


stream = os.popen(command)
output = stream.readlines()

start_addr = 0
end_addr = 0

for i in range(0, len(output)):
  if(output[i].startswith("  0x")):
    if(start_addr == 0):
      # Parse start_addr
      start_addr = output[i].strip().split(" ")[0]
    end_addr = output[i].strip().split(" ")

# Parse end_addr
last_addr = end_addr[0]
# Count legitimate end_addr contents
count = 0
for i in range(0, len(end_addr)):
  if(end_addr[i]!="" and not("0x" in end_addr[i]) and all(c in string.hexdigits for c in end_addr[i])):
    count += 1

end_addr = int(last_addr, 16) + (count*4)

print(start_addr)
print(hex(end_addr))
