import socket, json
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(("0.0.0.0",5005))
print("listening on UDP 5005...")
while True:
    d,_ = s.recvfrom(1024); print(json.loads(d))