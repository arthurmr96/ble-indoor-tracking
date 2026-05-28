# Neo4j — Grafo de Conhecimento (local)

Neo4j 5 Community self-managed via Docker para o projeto BLE Indoor Tracking.
Mantido pelo agente `neo4j-ingester`; demais agentes têm acesso somente leitura.

## Pré-requisitos

- Docker Engine ou Docker Desktop
- Docker Compose v2 (`docker compose`)

## Subir

```bash
cp neo4j/.env.example neo4j/.env
# Edite neo4j/.env e defina NEO4J_PASSWORD

docker compose -f neo4j/docker-compose.neo4j.yml --env-file neo4j/.env up -d
```

Aguarde o healthcheck ficar healthy:

```bash
docker compose -f neo4j/docker-compose.neo4j.yml --env-file neo4j/.env ps
```

## Verificar

- **Neo4j Browser**: http://localhost:7474
- Login: usuário e senha definidos em `neo4j/.env` (`NEO4J_USER` / `NEO4J_PASSWORD`)

## Conectar via CLI

No host (com `cypher-shell` instalado):

```bash
export $(grep -v '^#' neo4j/.env | xargs)
cypher-shell -a "$NEO4J_URI" -u "$NEO4J_USER" -p "$NEO4J_PASSWORD" "RETURN 1"
```

Via container:

```bash
docker exec -it ble-indoor-tracking-neo4j \
  cypher-shell -u neo4j -p "$NEO4J_PASSWORD" "RETURN 1"
```

## Parar

```bash
docker compose -f neo4j/docker-compose.neo4j.yml --env-file neo4j/.env down
```

Os dados persistem em `neo4j/data/` e `neo4j/logs/`.

## Reset completo

Com o container parado:

```bash
docker compose -f neo4j/docker-compose.neo4j.yml --env-file neo4j/.env down
rm -rf neo4j/data neo4j/logs
```

## Variáveis de ambiente

| Variável | Descrição |
|----------|-----------|
| `NEO4J_USER` | Usuário (padrão: `neo4j`) |
| `NEO4J_PASSWORD` | Senha local de desenvolvimento |
| `NEO4J_URI` | URI Bolt para agentes (`bolt://localhost:7687`) |
| `NEO4J_HTTP_PORT` | Porta do Browser (padrão: `7474`) |
| `NEO4J_BOLT_PORT` | Porta Bolt (padrão: `7687`) |

## Contexto para outros agentes

Após ingestão, consulte `neo4j/context-snapshot.md` (gerado pelo `neo4j-ingester`).
Para queries ad hoc, use `NEO4J_URI`, `NEO4J_USER` e `NEO4J_PASSWORD` do `.env`.
