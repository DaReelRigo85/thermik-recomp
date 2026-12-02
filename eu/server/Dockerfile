FROM python:3.12-slim
WORKDIR /app
COPY pw64_relay.py /app/pw64_relay.py
EXPOSE 46464/udp
ENTRYPOINT ["python3", "-u", "/app/pw64_relay.py", "--host", "0.0.0.0", "--port", "46464"]
