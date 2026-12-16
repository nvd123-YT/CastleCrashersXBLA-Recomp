FROM python:3.12-alpine
WORKDIR /app
COPY rendezvous.py .
EXPOSE 8787
ENTRYPOINT ["python3", "rendezvous.py", "--host", "0.0.0.0", "--port", "8787"]
