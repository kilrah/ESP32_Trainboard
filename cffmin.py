import urllib.request, json, sys

#addr="https://transport.opendata.ch/v1/stationboard?id=8501120&limit=8" # Lausanne
#addr="https://transport.opendata.ch/v1/stationboard?id=8504134&limit=8" # Payerne
#addr="https://transport.opendata.ch/v1/stationboard?id=8507000&limit=8" # Bern
addr="https://transport.opendata.ch/v1/stationboard?id=8503000&limit=8" # Zurich HB

try:
    outfile = sys.argv[1]
except:
    print("Usage: {} outputfile".format(sys.argv[0]))
    exit(1)

with urllib.request.urlopen(addr) as url:
    data = json.load(url)

out = dict()
out["station"] = data["station"]["name"]
cleaned = list()

for elem in data["stationboard"]:
    destination = elem["to"]
    departure = elem["passList"][0]["departure"][11:16]
    platform = elem["passList"][0]["platform"]
    delay = elem["passList"][0]["delay"]
    if not delay or delay == 0:
        delay = ""
    else:
        delay = str(delay)

    cleaned.append({"dest":destination, "dep":departure, "pf":platform, "del":delay})

out["data"] = cleaned
print(out)

with open(outfile, "w") as file:
    json.dump(out, file)


