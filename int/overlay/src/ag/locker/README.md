# Locker Integration Overlay

This folder is reserved for minimal glue between Bambu Studio UI/startup code and the proprietary locker implementation in `TREE/prop/src/locker`.

Rules:

- Do not place activation algorithms, DPAPI/state protection logic, key parsing rules, or activation protocol details here.
- Keep those details in `TREE/prop/src/locker`.
- This layer may expose only small adapter functions or include paths needed for the open-source integration build.
