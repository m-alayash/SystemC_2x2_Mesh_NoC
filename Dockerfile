FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends g++ libsystemc-dev python3 python3-matplotlib && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY src/noc.cpp /app/src/noc.cpp
COPY scripts/ /app/scripts/
RUN g++ -std=c++17 -O2 -Wall -Wextra -pedantic /app/src/noc.cpp -lsystemc -o /app/noc && chmod +x /app/scripts/run.sh
CMD ["/app/scripts/run.sh"]
