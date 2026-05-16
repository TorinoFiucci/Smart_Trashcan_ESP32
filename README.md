# Smart_Trashcan

ESP32 PlatformIO project for a smart trashcan (HCSR04 distance sensor, WiFi, MQTT).

How to use

- Initialize git and make initial commit: `git init`, `git add .`, `git commit -m "Initial commit"`
- Create a GitHub repo and push: use `gh repo create <name> --public --source=. --push` or create repo on github.com and add remote:

```
git remote add origin https://github.com/<your-username>/<repo>.git
git branch -M main
git push -u origin main
```

Do not commit sensitive files (secrets) — add them to `secrets.h` and keep it listed in `.gitignore`.
