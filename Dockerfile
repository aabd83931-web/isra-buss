# Israa Bus: build the C++ server, then run it in a small image.
FROM gcc:13 AS build
WORKDIR /src
COPY backend backend
RUN g++ -std=c++17 -O2 -Ibackend/include -pthread -static-libstdc++ -static-libgcc \
      $(find backend/src -name '*.cpp' | sort) -o israa_bus

FROM debian:bookworm-slim
WORKDIR /app
COPY --from=build /src/israa_bus /app/israa_bus
COPY public /app/public
ENV PORT=8080 TRUST_PROXY=1 TZ=Asia/Amman
RUN apt-get update && apt-get install -y --no-install-recommends tzdata && rm -rf /var/lib/apt/lists/*
EXPOSE 8080
CMD ["/app/israa_bus", "--no-console"]
