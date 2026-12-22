#!/usr/bin/env bash
# Runs one Claude Managed Agents session that reviews a pull request.
#
# Called by .github/workflows/pr-review.yml, which owns the trust boundary: this script runs from a
# checkout of the default branch and never touches the pull request's code. It is a script rather
# than workflow YAML because the `review` and `interrupt` steps share the token exchange and the API
# helpers, and because `shellcheck` can lint a file.
#
#   resolve    decide whether a review was properly requested, and look up the pull request's
#              head and base commits
#   review     start the session, wait for it to finish, check that a review was posted
#   interrupt  stop the session that a cancelled or failed `review` left behind
#
# Inputs come from the environment (set by the workflow), never from arguments, so nothing a pull
# request or a comment controls reaches a shell command line.
set -euo pipefail
# Header and token files below hold credentials.
umask 077

anthropic_url=${ANTHROPIC_BASE_URL:-https://api.anthropic.com}
github_url=${GITHUB_API_URL:-https://api.github.com}
anthropic_version=2026-10-21
anthropic_beta=managed-agents-2026-04-01
lock_file=.github/claude-review/claude-lock.json
# The lock file keys each resource by the path of its file, relative to the lock file.
agent_key=./agents/pr-reviewer.md
environment_key=./environments/pr-reviewer.yaml
poll_seconds=${POLL_SECONDS:-15}
# Shorter than the job's timeout-minutes, so the session is interrupted and the failure explained
# instead of the job being killed with no message.
timeout_seconds=${REVIEW_TIMEOUT_SECONDS:-1500}

work=$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/claude-review.XXXXXX")
trap 'rm -rf "$work"' EXIT
auth_header=$work/anthropic-header
token_expiry=$work/token-expiry

# Workflow commands go to stderr: the helpers below run inside command substitutions, which capture
# stdout, and the runner reads commands from both streams.
die() {
	echo "::error::$*" >&2
	exit 1
}

dollars() {
	printf '$%d.%02d' $(($1 / 100)) $(($1 % 100))
}

need_env() {
	local name
	for name in "$@"; do
		[[ -n ${!name:-} ]] || die "$name is not set"
	done
}

# Text from an API response ends up in log annotations, where a newline would start a new workflow
# command, so keep only plain characters.
safe() {
	tr -cd 'A-Za-z0-9 _.,:;/()@#=-' | head -c "${1:-300}"
}

# The summary of an Anthropic error body: `{"error": {"type", "message"}}`.
describe_error() {
	local body=$1
	{ jq -er '.error | select(.) | "\(.type): \(.message)"' "$body" 2>/dev/null || head -c 300 "$body" 2>/dev/null; } | safe
}

exchange_token() {
	need_env ACTIONS_ID_TOKEN_REQUEST_URL ACTIONS_ID_TOKEN_REQUEST_TOKEN \
		ANTHROPIC_ORGANIZATION_ID ANTHROPIC_WORKSPACE_ID ANTHROPIC_SERVICE_ACCOUNT_ID \
		ANTHROPIC_FEDERATION_RULE_ID
	local oidc=$work/oidc.json jwt=$work/oidc-jwt resp=$work/token.json access_token expires_in

	printf 'Authorization: Bearer %s\n' "$ACTIONS_ID_TOKEN_REQUEST_TOKEN" >"$work/oidc-header"
	# GitHub identity tokens carry a single-use jti, so every exchange needs a fresh one.
	curl --silent --show-error --fail-with-body --max-time 30 --header @"$work/oidc-header" \
		--output "$oidc" "$ACTIONS_ID_TOKEN_REQUEST_URL&audience=https://api.anthropic.com" ||
		die "Could not get a GitHub identity token; the job needs permission id-token: write"
	jq -j '.value // empty' "$oidc" >"$jwt"
	[[ -s $jwt ]] || die "GitHub returned no identity token"
	echo "::add-mask::$(<"$jwt")" >&2

	# --rawfile and a pipe keep the token out of the command line.
	jq -n --rawfile assertion "$jwt" \
		--arg rule "$ANTHROPIC_FEDERATION_RULE_ID" --arg org "$ANTHROPIC_ORGANIZATION_ID" \
		--arg account "$ANTHROPIC_SERVICE_ACCOUNT_ID" --arg workspace "$ANTHROPIC_WORKSPACE_ID" \
		'{grant_type: "urn:ietf:params:oauth:grant-type:jwt-bearer", assertion: $assertion,
		  federation_rule_id: $rule, organization_id: $org, service_account_id: $account,
		  workspace_id: $workspace}' |
		curl --silent --show-error --fail-with-body --max-time 30 --request POST \
			--header 'content-type: application/json' --data-binary @- \
			--output "$resp" "$anthropic_url/v1/oauth/token" ||
		die "Anthropic rejected the token exchange ($(describe_error "$resp")). The federation rule only accepts runs of this workflow from main."

	access_token=$(jq -r '.access_token // empty' "$resp")
	[[ -n $access_token ]] || die "The token exchange returned no access token"
	echo "::add-mask::$access_token" >&2
	expires_in=$(jq -r '.expires_in // 600' "$resp")
	printf 'Authorization: Bearer %s\n' "$access_token" >"$auth_header"
	# A file, not a variable: callers run `anthropic` in command substitutions, which cannot pass
	# state back. The margin covers a slow request that starts just before expiry.
	echo $(($(date +%s) + expires_in - 120)) >"$token_expiry"
	rm -f "$oidc" "$jwt" "$resp"
}

ensure_token() {
	local expiry=0
	[[ -f $token_expiry ]] && expiry=$(<"$token_expiry")
	(($(date +%s) < expiry)) || exchange_token
}

# anthropic <GET|POST> <path>: prints the response body; a POST reads its body from stdin. Returns
# non-zero, after describing the error on stderr, for any failure, so that callers decide whether
# it is fatal (creating the session) or worth another poll.
anthropic() {
	local method=$1 path=$2 out code rc=0
	local args=()
	ensure_token
	out=$(mktemp "$work/response.XXXXXX")
	# Only reads are retried: repeating a POST could start a second session.
	if [[ $method == POST ]]; then args+=(--data-binary @-); else args+=(--retry 3); fi
	code=$(curl --silent --show-error --fail-with-body --max-time 60 --connect-timeout 10 \
		--write-out '%{http_code}' --output "$out" --request "$method" "${args[@]}" \
		--header @"$auth_header" --header "anthropic-version: $anthropic_version" \
		--header "anthropic-beta: $anthropic_beta" \
		--header "anthropic-workspace-id: $ANTHROPIC_WORKSPACE_ID" \
		--header 'content-type: application/json' "$anthropic_url$path") || rc=$?
	if ((rc != 0)); then
		echo "Anthropic API $method ${path%%\?*} failed (curl $rc, HTTP ${code:-none}): $(describe_error "$out")" >&2
		rm -f "$out"
		return 1
	fi
	cat "$out"
	rm -f "$out"
}

# list_events <query>: prints one JSON array of every matching event, following pagination.
list_events() {
	local query=$1 page='' next n=0 resp
	local files=()
	while :; do
		resp=$work/events-$n.json
		anthropic GET "/v1/sessions/$session_id/events?$query${page:+&page=$page}" >"$resp" || return 1
		files+=("$resp")
		next=$(jq -r '.next_page // empty' "$resp")
		[[ -n $next ]] || break
		page=$(jq -rn --arg value "$next" '$value | @uri')
		n=$((n + 1))
		((n < 20)) || break
	done
	# Event pages hold whole tool results (a pull request diff, say), too large for a command line.
	local merged
	merged=$(jq -s '[.[].data[]?]' "${files[@]}") || return 1
	rm -f "${files[@]}"
	printf '%s\n' "$merged"
}

summary() {
	[[ -z ${GITHUB_STEP_SUMMARY:-} ]] || echo "$*" >>"$GITHUB_STEP_SUMMARY"
}

interrupt_session() {
	printf '%s\n' '{"events": [{"type": "user.interrupt"}]}' |
		anthropic POST "/v1/sessions/$session_id/events" >/dev/null ||
		echo "Could not interrupt session $session_id" >&2
}

# skip <reason>: ends the run without a review and without failing it. Used for everything that is
# merely not a review request, so that a stray comment does not show up as a red run. The reason
# must not contain text from the comment: the runner would act on a workflow command in it.
skip() {
	echo "review=false" >>"$GITHUB_OUTPUT"
	echo "::notice::No review: $*"
	exit 0
}

# trim <text>: removes the whitespace around text. A comment from the web form can end in a
# carriage return.
trim() {
	local text=$1
	text=${text#"${text%%[![:space:]]*}"}
	text=${text%"${text##*[![:space:]]}"}
	printf '%s' "$text"
}

# github_get <path> <output file>: prints the HTTP status, so that callers can tell "not found" from
# a failure. Needs $work/github-header.
github_get() {
	local code
	code=$(curl --silent --show-error --max-time 30 --retry 3 \
		--header @"$work/github-header" --header 'Accept: application/vnd.github+json' \
		--header 'X-GitHub-Api-Version: 2022-11-28' --write-out '%{http_code}' \
		--output "$2" "$github_url$1") || code=000
	printf '%s' "$code"
}

cmd_resolve() {
	need_env REPOSITORY EVENT_NAME PR_NUMBER GH_TOKEN GITHUB_OUTPUT
	[[ $PR_NUMBER =~ ^[1-9][0-9]{0,8}$ ]] || die "The pull request number must be a positive integer"
	# The federation rule only accepts this workflow when it runs from main. Say so now rather than
	# with an opaque 401 at the token exchange.
	[[ ${GITHUB_REF:-} == refs/heads/main ]] ||
		die "Run this workflow from main: the federation rule rejects any other ref"
	printf 'Authorization: Bearer %s\n' "$GH_TOKEN" >"$work/github-header"

	local perm=$work/permission.json pr=$work/pr.json code level head_sha base_sha state
	case $EVENT_NAME in
	workflow_dispatch)
		# Only people who can write to the repository can dispatch a workflow, so there is nothing
		# further to check.
		;;
	issue_comment)
		# The workflow's `if` only checked that the comment starts with the command.
		[[ $(trim "${COMMENT_BODY:-}") == /review ]] || skip "the comment is not exactly /review"
		# A login is the only thing that goes into the URL below. Anything outside GitHub's alphabet
		# (a path separator, say) is refused rather than escaped.
		[[ ${COMMENTER:-} =~ ^[A-Za-z0-9][A-Za-z0-9_-]{0,38}$ ]] || skip "the commenter is not a user that can have write access"
		# The comment event carries the commenter's association with the repository, but it would call
		# an organization member with no access to this repository a member. Ask for the permission
		# itself: it is the highest role granted by the repository, teams and organization.
		code=$(github_get "/repos/$REPOSITORY/collaborators/$COMMENTER/permission" "$perm")
		case $code in
		200) level=$(jq -er '.permission' "$perm") || die "GitHub returned no permission for the commenter" ;;
		404) level=none ;;
		*) die "Could not look up the commenter's permission (HTTP $code: $(head -c 300 "$perm" | safe))" ;;
		esac
		# `permission` maps the maintain role to write, so this also covers custom roles built on it.
		case $level in
		admin | maintain | write) ;;
		*) skip "the commenter does not have write access to the repository" ;;
		esac
		;;
	*) die "Unsupported event $(safe <<<"$EVENT_NAME")" ;;
	esac

	code=$(github_get "/repos/$REPOSITORY/pulls/$PR_NUMBER" "$pr")
	[[ $code == 200 ]] || die "Could not read pull request #$PR_NUMBER (HTTP $code: $(head -c 300 "$pr" | safe))"
	state=$(jq -r '.state' "$pr")
	head_sha=$(jq -r '.head.sha' "$pr")
	base_sha=$(jq -r '.base.sha' "$pr")
	[[ $head_sha =~ ^[0-9a-f]{40}$ && $base_sha =~ ^[0-9a-f]{40}$ ]] ||
		die "Pull request #$PR_NUMBER has unexpected commit SHAs"
	if [[ $state != open ]]; then
		# A comment on a closed pull request is not worth a red run; a dispatch is a request somebody
		# is waiting for.
		[[ $EVENT_NAME == issue_comment ]] || die "Pull request #$PR_NUMBER is not open"
		skip "pull request #$PR_NUMBER is not open"
	fi

	# The commits are read now rather than taken from the event, so the review is of the pull
	# request as it is when it starts. Outputs are not trusted data downstream: they are validated
	# above and reach later steps only through env.
	{
		echo "review=true"
		echo "number=$PR_NUMBER"
		echo "head_sha=$head_sha"
		echo "base_sha=$base_sha"
	} >>"$GITHUB_OUTPUT"
	echo "Pull request #$PR_NUMBER: head ${head_sha:0:12}, base ${base_sha:0:12}"
}

cmd_review() {
	need_env REPOSITORY PR_NUMBER HEAD_SHA BASE_SHA GH_TOKEN VAULT_ID BUDGET_CENTS GITHUB_ENV \
		ANTHROPIC_WORKSPACE_ID
	[[ $PR_NUMBER =~ ^[1-9][0-9]{0,8}$ ]] || die "Invalid pull request number"
	# HEAD_SHA and BASE_SHA come from the workflow; cmd_resolve's lowercase variables are its own.
	# shellcheck disable=SC2153
	[[ $HEAD_SHA =~ ^[0-9a-f]{40}$ && $BASE_SHA =~ ^[0-9a-f]{40}$ ]] || die "Invalid commit SHA"
	[[ $BUDGET_CENTS =~ ^[1-9][0-9]*$ ]] || die "BUDGET_CENTS must be a whole number of US cents"

	# The IDs come from the lock file `ant apply` writes. It is read from the default branch checkout,
	# so a pull request cannot point the reviewer at another agent.
	[[ -f $lock_file ]] ||
		die "$lock_file is missing: run \`ant apply\` in .github/claude-review and commit the lock file"
	local agent_id environment_id
	agent_id=$(jq -er --arg key "$agent_key" '.resources[$key].id // empty' "$lock_file") ||
		die "$lock_file has no entry for $agent_key"
	environment_id=$(jq -er --arg key "$environment_key" '.resources[$key].id // empty' "$lock_file") ||
		die "$lock_file has no entry for $environment_key"

	local run_url="${GITHUB_SERVER_URL:-https://github.com}/$REPOSITORY/actions/runs/${GITHUB_RUN_ID:-0}"
	# Identifiers only. Nothing the pull request's author wrote goes into this message: the agent
	# reads the title, description and diff itself, as tool results.
	local kickoff="Review pull request #$PR_NUMBER in $REPOSITORY.
Base commit: $BASE_SHA
Head commit: $HEAD_SHA
The repository is mounted at /workspace/repo and checked out at the head commit.
Follow your instructions to read the pull request and post one review."

	session_id=$(jq -n \
		--arg agent "$agent_id" --arg environment "$environment_id" --arg vault "$VAULT_ID" \
		--arg url "https://github.com/$REPOSITORY" --arg sha "$HEAD_SHA" --arg budget "$BUDGET_CENTS" \
		--arg title "PR #$PR_NUMBER review (${HEAD_SHA:0:12})" --arg kickoff "$kickoff" \
		--arg repository "$REPOSITORY" --arg pr "$PR_NUMBER" --arg run_url "$run_url" \
		'{
			agent: $agent,
			environment_id: $environment,
			title: $title,
			vault_ids: [$vault],
			budget: {type: "limit", max_list_cost: {amount: $budget, currency: "USD"}},
			resources: [{
				type: "github_repository",
				url: $url,
				mount_path: "/workspace/repo",
				authorization_token: $ENV.GH_TOKEN,
				checkout: {type: "commit", sha: $sha}
			}],
			initial_events: [{type: "user.message", content: [{type: "text", text: $kickoff}]}],
			metadata: {repository: $repository, pull_request: $pr, head_sha: $sha, run_url: $run_url}
		}' | anthropic POST /v1/sessions | jq -r '.id // empty') ||
		die "Could not create the session"
	[[ $session_id =~ ^sesn_[A-Za-z0-9]+$ ]] || die "The API returned an unexpected session ID"
	# Before anything else can fail, so the workflow's cleanup step can interrupt it.
	echo "CLAUDE_SESSION_ID=$session_id" >>"$GITHUB_ENV"

	local console="https://platform.claude.com/workspaces/$ANTHROPIC_WORKSPACE_ID/agents/sessions/$session_id"
	echo "Session $session_id: $console"
	summary "### Claude review of #$PR_NUMBER"
	summary ""
	summary "- Head commit: \`${HEAD_SHA:0:12}\`"
	summary "- Session: [\`$session_id\`]($console)"

	local deadline=$((SECONDS + timeout_seconds)) failures=0 status type reason outcome=''
	while [[ -z $outcome ]]; do
		if ((SECONDS >= deadline)); then
			interrupt_session
			summary "- Result: timed out after $((timeout_seconds / 60)) minutes"
			die "The session did not finish within $((timeout_seconds / 60)) minutes and was interrupted: $console"
		fi
		sleep "$poll_seconds"
		# The newest status event is the session's state; the status field on the session itself can
		# lag it. A new session has none until it first goes idle.
		if ! status=$(anthropic GET "/v1/sessions/$session_id/events?types%5B%5D=session.status_idle&types%5B%5D=session.status_running&types%5B%5D=session.status_terminated&order=desc&limit=1"); then
			failures=$((failures + 1))
			((failures < 5)) || die "Lost contact with the session after $failures failed polls: $console"
			continue
		fi
		failures=0
		type=$(jq -r '.data[0].type // "none"' <<<"$status")
		reason=$(jq -r '.data[0].stop_reason.type // ""' <<<"$status")
		# Idle is not done: the session also goes idle while it waits for a tool confirmation. Only
		# an idle with another stop reason, or termination, ends the run.
		case $type:$reason in
		session.status_terminated:*) outcome=terminated ;;
		session.status_idle:requires_action)
			interrupt_session
			summary "- Result: paused for a tool confirmation"
			die "The session is waiting for a tool confirmation and nobody can answer it. Check the permission policies in the agent definition: $console"
			;;
		session.status_idle:*) outcome=${reason:-unknown} ;;
		esac
	done

	local cost cents
	cents=$(anthropic GET "/v1/sessions/$session_id" | jq -r '.usage.list_cost.amount // empty') || cents=''
	cost=unknown
	[[ ! $cents =~ ^[0-9]+$ ]] || cost=$(dollars "$cents")
	summary "- Cost: $cost of $(dollars "$BUDGET_CENTS") at list price"
	echo "Session ended: $outcome, cost $cost"

	local events report posted errors terminal not_comment
	events=$(list_events 'types%5B%5D=agent.mcp_tool_use&types%5B%5D=agent.mcp_tool_result&types%5B%5D=session.error&order=asc') ||
		die "Could not read the session's events: $console"
	report=$(jq -c '
		. as $events
		| [$events[] | select(.type == "agent.mcp_tool_result" and ((.is_error // false) | not)) | .mcp_tool_use_id] as $ok
		| [$events[]
			| select(.type == "agent.mcp_tool_use" and (.name | endswith("pull_request_review_write"))
				and (.input.method == "submit_pending"
					or (.input.method == "create" and ((.input.event // "") != ""))))
			| select(.id as $id | any($ok[]; . == $id))
			| .input.event // ""] as $submitted
		| [$events[] | select(.type == "session.error")] as $errors
		| {
			posted: ($submitted | length),
			not_comment: ($submitted | map(select(. != "COMMENT")) | unique),
			errors: ($errors | map(.error.type // "unknown") | unique),
			terminal: ($errors | map(select(.error.retry_status.type == "terminal") | .error.type // "unknown") | unique)
		}' <<<"$events") || die "Could not parse the session's events: $console"
	posted=$(jq -r '.posted' <<<"$report")
	errors=$(jq -r '.errors | join(", ")' <<<"$report" | safe)
	terminal=$(jq -r '.terminal | join(", ")' <<<"$report" | safe)
	not_comment=$(jq -r '.not_comment | join(", ")' <<<"$report" | safe)
	[[ -z $errors ]] || echo "::warning::The session reported errors: $errors"

	# From here on, report every problem before failing, so one run shows all of them.
	local failed=''
	case $outcome in
	budget_reached)
		failed="The session reached its budget of $(dollars "$BUDGET_CENTS"); the review is probably incomplete" ;;
	retries_exhausted) failed="The session gave up after repeated errors (${errors:-no error events})" ;;
	refusal) failed="The model refused to continue" ;;
	terminated) [[ -z $terminal ]] || failed="The session terminated with an error ($terminal)" ;;
	end_turn) ;;
	*) failed="The session ended with an unexpected stop reason ($(safe <<<"$outcome"))" ;;
	esac
	if [[ -z $failed ]] && ((posted == 0)); then
		failed="The session finished without submitting a review (see the session for why)"
	fi
	# The prompt says COMMENT only, and the allowlist cannot restrict a tool's arguments, so this is
	# the only place a stray approval is noticed.
	if [[ -n $not_comment ]]; then
		failed="${failed:+$failed; }The reviewer submitted a review with event $not_comment instead of COMMENT"
	fi
	((posted <= 1)) || echo "::warning::The reviewer submitted $posted reviews instead of one"

	if [[ -n $failed ]]; then
		summary "- Result: failed ($failed)"
		die "$failed: $console"
	fi
	summary "- Result: review posted"
	echo "Review posted"
}

cmd_interrupt() {
	need_env CLAUDE_SESSION_ID ANTHROPIC_WORKSPACE_ID
	session_id=$CLAUDE_SESSION_ID
	[[ $session_id =~ ^sesn_[A-Za-z0-9]+$ ]] || die "Invalid session ID"
	interrupt_session
	echo "Interrupted session $session_id"
}

case ${1:-} in
resolve) cmd_resolve ;;
review) cmd_review ;;
interrupt) cmd_interrupt ;;
*) die "Usage: $0 resolve|review|interrupt" ;;
esac
