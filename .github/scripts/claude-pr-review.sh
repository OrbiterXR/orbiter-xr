#!/usr/bin/env bash
# Runs one Claude Managed Agents session that reviews a pull request.
#
# Called by .github/workflows/pr-review.yml, which owns the trust boundary: this script runs from a
# checkout of the default branch and never touches the pull request's code. It is a script rather
# than workflow YAML because the `review` and `interrupt` steps share the token exchange and the API
# helpers, and because `shellcheck` can lint a file.
#
# The agent cannot write to GitHub. It ends its work with a `submit_review` custom tool call; the
# `review` command validates the input, posts the inline comments as a COMMENT review, creates or
# edits the pull request's one status comment, both with the GitHub App's token (so that the bot is
# their author), and returns the outcome to the session as the tool's result.
#
#   resolve    decide whether a review was properly requested, and look up the pull request's
#              head and base commits
#   review     start the session, answer its submit_review call by posting the result as the
#              GitHub App, wait for the session to finish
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
# Limits for what the agent may submit. They match the tool's schema in the agent definition, which
# the script does not rely on: the notes and all of the folded comments must fit in a comment
# (65,536).
max_comments=30
max_comment=1500
max_notes=5
max_note=600
# How a later run finds the status comment to edit. Invisible in the rendered comment, and the body
# must start with it: a new comment fires `issue_comment`, and the workflow ignores this one only
# because it does not start with /review.
sticky_marker='<!-- orbiter-xr-ai-review -->'
# One retry after a refused submission: enough to fix a mistake, not enough to loop on one.
max_attempts=2
poll_seconds=${POLL_SECONDS:-15}
# Shorter than the job's timeout-minutes, so the session is interrupted and the failure explained
# instead of the job being killed with no message.
timeout_seconds=${REVIEW_TIMEOUT_SECONDS:-1500}

work=$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/claude-review.XXXXXX")
trap 'rm -rf "$work"' EXIT
auth_header=$work/anthropic-header
token_expiry=$work/token-expiry
# The token that `github_call` sends. `resolve` reads with the job's token and `review` writes with
# the app's.
gh_header=$work/github-header

# What the session's submit_review calls have led to; see `answer_tool_calls`.
# `posted` means something is on the pull request, so nothing may be submitted again.
posted=0 gave_up=0 attempts=0 extra_calls=0
submit_problem='' identity_problem='' sticky_problem='' review_url='' sticky_url=''
result_text='' result_error=true
declare -A call_done call_text call_error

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

# github_call <method> <path> <output file> [<json file>]: prints the HTTP status, so that callers
# can tell "not found" from a failure. Sends the token in $gh_header.
github_call() {
	local method=$1 path=$2 out=$3 data=${4:-} code
	local args=()
	# Only reads are retried: repeating a POST could post a second review or comment.
	if [[ $method == GET ]]; then
		args+=(--retry 3)
	else
		args+=(--data-binary @"$data" --header 'content-type: application/json')
	fi
	code=$(curl --silent --show-error --max-time 30 --request "$method" "${args[@]}" \
		--header @"$gh_header" --header 'Accept: application/vnd.github+json' \
		--header 'X-GitHub-Api-Version: 2022-11-28' --write-out '%{http_code}' \
		--output "$out" "$github_url$path") || code=000
	printf '%s' "$code"
}

cmd_resolve() {
	need_env REPOSITORY EVENT_NAME PR_NUMBER GH_TOKEN GITHUB_OUTPUT
	[[ $PR_NUMBER =~ ^[1-9][0-9]{0,8}$ ]] || die "The pull request number must be a positive integer"
	# The federation rule only accepts this workflow when it runs from main. Say so now rather than
	# with an opaque 401 at the token exchange.
	[[ ${GITHUB_REF:-} == refs/heads/main ]] ||
		die "Run this workflow from main: the federation rule rejects any other ref"
	printf 'Authorization: Bearer %s\n' "$GH_TOKEN" >"$gh_header"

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
		code=$(github_call GET "/repos/$REPOSITORY/collaborators/$COMMENTER/permission" "$perm")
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

	code=$(github_call GET "/repos/$REPOSITORY/pulls/$PR_NUMBER" "$pr")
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

# problems_in <file>: prints one line per problem with what the agent submitted; nothing if it is
# valid. The text goes back to the agent, so it names what to fix.
problems_in() {
	jq -r --argjson max_comments "$max_comments" --argjson max_comment "$max_comment" \
		--argjson max_notes "$max_notes" --argjson max_note "$max_note" '
		def int: type == "number" and . == floor and . >= 1 and . <= 10000000;
		def text($max): type == "string" and length >= 1 and length <= $max;
		def unknown($allowed): keys - $allowed | select(length > 0) | join(", ");
		if type != "object" then "The input must be a JSON object"
		else
			(unknown(["complete", "comments", "notes"]) | "Unknown properties: \(.). Use only complete, comments and notes; there is no summary"),
			(if (.complete | type) == "boolean" then empty else "complete must be true or false" end),
			(if has("notes") | not then empty
			 else .notes |
				if type != "array" then "notes must be an array of strings"
				elif length > $max_notes then "notes has \(length) entries and the limit is \($max_notes)"
				else
					to_entries[] | select(.value | text($max_note) | not)
					| "notes[\(.key)] must be text of 1 to \($max_note) characters"
				end
			 end),
			(if .complete == false and (.notes == null or .notes == [])
				then "complete is false: say in notes what was not covered and why" else empty end),
			(.comments |
				if type != "array" then "comments must be an array, empty if there are no findings"
				elif length > $max_comments then "comments has \(length) entries and the limit is \($max_comments): keep the most important"
				else
					to_entries[] | "comments[\(.key)]" as $at | .value |
					if type != "object" then "\($at) must be an object"
					else
						(unknown(["path", "line", "side", "start_line", "body"]) | "\($at) has unknown properties: \(.)"),
						(if (.path | text(400)) and (.path | explode | all(. >= 32)) then empty else "\($at).path must be a file path" end),
						(if (.line | int) then empty else "\($at).line must be a positive integer" end),
						(if .side == "RIGHT" or .side == "LEFT" then empty
							else "\($at).side must be RIGHT (added or unchanged line) or LEFT (deleted line)" end),
						(if has("start_line") and ((.start_line | int | not) or ((.line | int) and .start_line >= .line))
							then "\($at).start_line must be a positive integer below line" else empty end),
						(if (.body | text($max_comment)) then empty else "\($at).body must be text of 1 to \($max_comment) characters" end)
					end
				end)
		end' "$1"
}

# diff_ranges <output file>: writes {path: {RIGHT: [[first, last], ...], LEFT: [...]}}, the new-file
# and old-file lines that the pull request's diff shows in each file. Only those lines can carry a
# comment on that side, and a range of lines has to lie in one hunk. A file without a patch (binary,
# or too large for the API) gets no ranges, so its comments move into the status comment.
diff_ranges() {
	local page=1 resp code
	local pages=()
	while :; do
		resp=$work/files-$page.json
		code=$(github_call GET "/repos/$REPOSITORY/pulls/$PR_NUMBER/files?per_page=100&page=$page" "$resp")
		[[ $code == 200 ]] || return 1
		pages+=("$resp")
		# The API lists at most 3000 files, 100 to a page.
		(($(jq length "$resp") == 100 && page < 30)) || break
		page=$((page + 1))
	done
	jq -s '
		# The header omits a count of 1; a count of 0 means the hunk has no lines on that side.
		def span($start; $count):
			($start | tonumber) as $first | (($count // "1") | tonumber) as $n
			| select($n > 0) | [$first, $first + $n - 1];
		[.[][] | {key: .filename, value: (
			[.patch // "" | split("\n")[] | select(startswith("@@ "))
				| capture("^@@ -(?<old>[0-9]+)(?:,(?<old_count>[0-9]+))? \\+(?<new>[0-9]+)(?:,(?<new_count>[0-9]+))? @@")]
			| {RIGHT: map(span(.new; .new_count)), LEFT: map(span(.old; .old_count))})}]
		| from_entries' "${pages[@]}" >"$1"
	rm -f "${pages[@]}"
}

# build_review <submission> <ranges file, or "" if unknown> <mode> <output>: the request for GitHub's
# create-review endpoint, the sections of the status comment, and how many comments are inline and
# how many were folded into those sections. Mode `split` keeps the comments that sit on a line the
# diff shows and folds the rest, `inline` keeps all of them (the diff could not be read), `folded`
# keeps none (GitHub refused the anchors). The text is written here and not by the agent, so that it
# cannot turn into a report of what was examined. The review has no body, and its event is a
# constant: nothing the agent sends can change it.
build_review() {
	# A file, not an argument: the ranges of a large pull request would exceed the length of one.
	local range_args=(--argjson ranges '[null]')
	[[ -z $2 ]] || range_args=(--slurpfile ranges "$2")
	# shellcheck disable=SC2153
	jq "${range_args[@]}" --arg mode "$3" --arg sha "$HEAD_SHA" '
		. as $submission
		| (.comments | map(
			if $mode == "folded" then . + {anchored: false}
			elif $mode == "inline" or $ranges[0] == null then . + {anchored: true, range_lost: false}
			else
				. as $c
				| ($ranges[0][$c.path][$c.side] // [] | map(select(.[0] <= $c.line and $c.line <= .[1])) | first) as $hunk
				| if $hunk == null then . + {anchored: false}
				  else . + {anchored: true, range_lost: (has("start_line") and .start_line < $hunk[0])} end
			end)) as $all
		| ($all | map(select(.anchored))) as $inline
		| ($all | map(select(.anchored | not))) as $folded
		| {
			inline: ($inline | length),
			folded: ($folded | length),
			sections: [
				(if $submission.complete then empty
				 else "**Incomplete review:** not all of this change was covered." end),
				($submission.notes // [] | select(length > 0)
					| map("- " + gsub("\n"; "\n  ")) | join("\n")),
				($folded | select(length > 0)
					| "**Comments that could not be placed on a changed line**\n\n"
						+ (map("- `\(.path):\(.line | floor)`"
							+ (if .side == "LEFT" then " (deleted line, old file)" else "" end)
							+ ": " + (.body | gsub("\n"; "\n  "))) | join("\n")))
			],
			review: {
				commit_id: $sha,
				event: "COMMENT",
				comments: ($inline | map(
					{path, line: (.line | floor), side,
					 body: (if .range_lost then "(Lines \(.start_line | floor) to \(.line | floor).) " + .body else .body end)}
					+ (if has("start_line") and (.range_lost | not) then {start_line: (.start_line | floor), start_side: .side} else {} end)))
			}
		}' "$1" >"$4"
}

# sticky_body <built file> <review URL, or ""> <output>: the request that creates or edits the status
# comment.
sticky_body() {
	jq --arg marker "$sticky_marker" --arg sha "${HEAD_SHA:0:12}" --arg url "$2" '
		.inline as $n
		| (if $n == 1 then "1 inline comment" else "\($n) inline comments" end) as $count
		| {body: ([
				"\($marker)\nReviewed commit `\($sha)`.",
				.sections[],
				(if $n > 0 then (if $url == "" then "\($count)." else "[\($count)](\($url))." end)
				 elif .sections == [] then "No findings."
				 else empty end)
			] | join("\n\n"))}' "$1" >"$3"
}

# find_sticky: prints the ID of the oldest status comment on the pull request, or nothing if there is
# none. The author has to match as well as the marker: anyone can post a comment with the marker, and
# the app's token can edit other people's comments, so the marker alone would let this script
# overwrite a stranger's comment. Returns non-zero if the comments could not be read, so that the
# caller does not take that for "none" and create a duplicate.
find_sticky() {
	local page=1 resp=$work/comments.json code id
	while :; do
		code=$(github_call GET "/repos/$REPOSITORY/issues/$PR_NUMBER/comments?per_page=100&page=$page" "$resp")
		if [[ $code != 200 ]]; then
			echo "::warning::Could not list the pull request's comments (HTTP $code: $(head -c 300 "$resp" | safe))" >&2
			return 1
		fi
		# The API lists the oldest first.
		id=$(jq -r --arg marker "$sticky_marker" --arg login "${APP_SLUG}[bot]" '
			[.[] | select(.user.login == $login and .user.type == "Bot" and (.body // "" | startswith($marker)))]
			| first | .id // empty' "$resp") || return 1
		[[ -z $id ]] || break
		(($(jq length "$resp") == 100 && page < 30)) || break
		page=$((page + 1))
	done
	rm -f "$resp"
	printf '%s' "$id"
}

# note_identity <problem>: both the review and the status comment can have the wrong author.
note_identity() {
	identity_problem="${identity_problem:+$identity_problem; }$1"
}

# upsert_sticky <built file>: creates the status comment, or edits the one an earlier run created.
# Sets $sticky_url, or returns non-zero with the reason in $sticky_error.
upsert_sticky() {
	local data=$work/sticky.json resp=$work/sticky-response.json id method path want code login
	id=$(find_sticky) || {
		sticky_error="the pull request's comments could not be read"
		return 1
	}
	if [[ -n $id ]]; then
		method=PATCH path=/repos/$REPOSITORY/issues/comments/$id want=200
	else
		method=POST path=/repos/$REPOSITORY/issues/$PR_NUMBER/comments want=201
	fi
	sticky_body "$1" "$review_url" "$data" || {
		sticky_error="its text could not be composed"
		return 1
	}
	code=$(github_call "$method" "$path" "$resp" "$data")
	if [[ $code != "$want" ]]; then
		sticky_error="HTTP $code: $(head -c 300 "$resp" | safe)"
		return 1
	fi
	sticky_url=$(jq -r '.html_url // empty' "$resp")
	[[ $sticky_url == https://github.com/* ]] || sticky_url=''
	if ! jq -e --arg login "${APP_SLUG}[bot]" '.user.login == $login and .user.type == "Bot"' "$resp" >/dev/null; then
		login=$(jq -r '.user.login // "unknown"' "$resp" | safe 60)
		note_identity "The status comment was written, but its author is not ${APP_SLUG}[bot] (author $login)"
	fi
}

# publish_review <submission>: posts the inline comments as a review, if there are any, then writes
# the status comment, and sets the state and the result text for the agent.
publish_review() {
	local submission=$1 ranges=$work/ranges.json mode=split built=$work/built.json
	local payload=$work/review-payload.json resp=$work/review-response.json code inline folded login
	local sticky_error=''
	if ! diff_ranges "$ranges"; then
		echo "::warning::Could not read the pull request's files; posting the comments where the agent put them" >&2
		ranges='' mode=inline
	fi
	while :; do
		build_review "$submission" "$ranges" "$mode" "$built"
		inline=$(jq '.inline' "$built")
		# A review is only for inline comments; everything else belongs in the status comment.
		((inline > 0)) || break
		jq '.review' "$built" >"$payload"
		code=$(github_call POST "/repos/$REPOSITORY/pulls/$PR_NUMBER/reviews" "$resp" "$payload")
		if [[ $code == 200 || $code == 201 ]]; then
			# Set now: whatever happens next, a second submission would duplicate these comments.
			posted=1
			review_url=$(jq -r '.html_url // empty' "$resp")
			[[ $review_url == https://github.com/* ]] || review_url=''
			# The point of the app: the review must be its bot's, on the commit that was reviewed.
			if ! jq -e --arg login "${APP_SLUG}[bot]" --arg sha "$HEAD_SHA" \
				'.user.login == $login and .user.type == "Bot" and .state == "COMMENTED" and .commit_id == $sha' "$resp" >/dev/null; then
				login=$(jq -r '.user.login // "unknown"' "$resp" | safe 60)
				note_identity "A review was posted, but it is not a COMMENT review by ${APP_SLUG}[bot] on the head commit (author $login)"
			fi
			break
		fi
		if [[ $code == 422 ]]; then
			# The anchors are checked against the diff by GitHub, which has the last word. One comment
			# that GitHub refuses must not lose the review, so the comments move into the status comment.
			echo "::warning::GitHub refused the inline comments ($(head -c 300 "$resp" | safe)); putting them in the status comment instead" >&2
			mode=folded
			continue
		fi
		gave_up=1
		submit_problem="GitHub refused the review (HTTP $code: $(head -c 300 "$resp" | safe))"
		result_text="GitHub refused the review, and the agent cannot fix that. Do not call submit_review again; say in your final message that the review could not be posted."
		return
	done
	folded=$(jq '.folded' "$built")
	if ! upsert_sticky "$built"; then
		echo "::warning::Could not write the status comment ($sticky_error)" >&2
		if ((posted)); then
			sticky_problem="The status comment could not be written ($sticky_error), but the review with inline comments was posted${review_url:+: $review_url}"
			result_error=false
			result_text="A review with $inline inline comments was posted, but the status comment could not be written, and the agent cannot fix that. Do not call submit_review again; say so in your final message."
		else
			gave_up=1
			submit_problem="Could not write the status comment ($sticky_error)"
			result_text="GitHub refused the status comment, so nothing was posted, and the agent cannot fix that. Do not call submit_review again; say in your final message that the review could not be posted."
		fi
		return
	fi
	posted=1
	result_error=false
	result_text="Posted the status comment and $inline inline comments"
	((folded == 0)) || result_text+="; $folded comments moved into the status comment because they could not be placed inline"
	result_text+=". Do not call submit_review again; finish with one sentence."
}

# handle_submit <input file>: decides what to do with one submit_review call and sets $result_text and
# $result_error, which are returned to the agent. The side effect (posting) happens at most once.
handle_submit() {
	local input=$1 problems
	result_error=true
	if ((posted)); then
		extra_calls=$((extra_calls + 1))
		result_text="A review was already posted for this pull request. Do not call submit_review again; finish with one sentence."
		return
	fi
	if ((gave_up)); then
		result_text="No more submissions are accepted. Stop and say in your final message what failed."
		return
	fi
	attempts=$((attempts + 1))
	problems=$(problems_in "$input") || problems="The input is not valid JSON"
	if [[ -n $problems ]]; then
		submit_problem=$(head -n 1 <<<"$problems" | safe)
		if ((attempts >= max_attempts)); then
			gave_up=1
			result_text="The review was not posted: $problems"$'\n'"This was the last attempt. Do not call submit_review again; say in your final message that the review could not be posted."
		else
			result_text="The review was not posted. Fix the following and call submit_review once more:"$'\n'"$problems"
		fi
		return
	fi
	publish_review "$input"
}

# send_tool_result <call id>: answers one call with the text and error flag cached for it.
send_tool_result() {
	jq -n --arg id "$1" --argjson error "${call_error[$1]}" --arg text "${call_text[$1]}" \
		'{events: [{type: "user.custom_tool_result", custom_tool_use_id: $id,
			content: [{type: "text", text: $text}], is_error: $error}]}' |
		anthropic POST "/v1/sessions/$session_id/events" >/dev/null
}

# answer_tool_calls <stop reason's event ids, as a JSON array>: answers every custom tool call that
# the session is waiting on. Sets $handled to the number of calls it answered and $waiting_on to
# the number of events the session is blocked on that this function cannot answer. Returns non-zero
# if the events could not be read.
answer_tool_calls() {
	local events plan call id name input
	handled=0
	events=$(list_events 'types%5B%5D=agent.custom_tool_use&types%5B%5D=user.custom_tool_result&order=asc') || return 1
	# A call carries the server's decision (evaluated_permission). Without one, only a call that the
	# idle event lists is safe to run.
	plan=$(jq -c --argjson stop "$1" '
		[.[] | select(.type == "user.custom_tool_result") | .custom_tool_use_id] as $answered
		| [.[] | select(.type == "agent.custom_tool_use")
			| select(.id as $id | any($answered[]; . == $id) | not)
			| select(.evaluated_permission == "allow"
				or (.evaluated_permission == null and (.id as $id | any($stop[]; . == $id))))
			| {id, name, input}] as $calls
		| {calls: $calls, waiting: ($stop - $answered - [$calls[].id] | length)}' <<<"$events") || return 1
	waiting_on=$(jq -r '.waiting' <<<"$plan")
	while IFS= read -r call; do
		id=$(jq -r '.id' <<<"$call")
		[[ $id =~ ^[A-Za-z0-9_]+$ ]] || continue
		if [[ -z ${call_done[$id]:-} ]]; then
			name=$(jq -r '.name' <<<"$call")
			if [[ $name == submit_review ]]; then
				input=$work/submission-$id.json
				jq '.input' <<<"$call" >"$input"
				handle_submit "$input"
			else
				result_error=true
				result_text="There is no tool called $(safe 60 <<<"$name"). Use submit_review."
			fi
			call_done[$id]=1 call_text[$id]=$result_text call_error[$id]=$result_error
		fi
		if send_tool_result "$id"; then
			handled=$((handled + 1))
		else
			echo "Could not answer the tool call $id; trying again at the next poll" >&2
		fi
	done < <(jq -c '.calls[]' <<<"$plan")
}

cmd_review() {
	need_env REPOSITORY PR_NUMBER HEAD_SHA BASE_SHA GH_TOKEN APP_TOKEN APP_SLUG VAULT_ID BUDGET_CENTS \
		GITHUB_ENV ANTHROPIC_WORKSPACE_ID
	[[ $PR_NUMBER =~ ^[1-9][0-9]{0,8}$ ]] || die "Invalid pull request number"
	# HEAD_SHA and BASE_SHA come from the workflow; cmd_resolve's lowercase variables are its own.
	# shellcheck disable=SC2153
	[[ $HEAD_SHA =~ ^[0-9a-f]{40}$ && $BASE_SHA =~ ^[0-9a-f]{40}$ ]] || die "Invalid commit SHA"
	[[ $BUDGET_CENTS =~ ^[1-9][0-9]*$ ]] || die "BUDGET_CENTS must be a whole number of US cents"
	[[ $APP_SLUG =~ ^[a-z0-9][a-z0-9-]{0,38}$ ]] || die "Invalid app slug"
	# The action that creates the token masks it too; this covers a run of the script by itself.
	echo "::add-mask::$APP_TOKEN" >&2
	printf 'Authorization: Bearer %s\n' "$APP_TOKEN" >"$work/app-header"
	gh_header=$work/app-header

	# The IDs come from the lock file `ant apply` writes. It is read from the default branch checkout,
	# so a pull request cannot point the reviewer at another agent.
	[[ -f $lock_file ]] ||
		die "$lock_file is missing: run \`ant apply\` in .github/claude-review and commit the lock file"
	local agent_id agent_version environment_id
	agent_id=$(jq -er --arg key "$agent_key" '.resources[$key].id // empty' "$lock_file") ||
		die "$lock_file has no entry for $agent_key"
	# The version, not "latest": this script and the agent it was written for change together, in the
	# commit that updates the lock file, and not when `ant apply` runs.
	agent_version=$(jq -er --arg key "$agent_key" '.resources[$key].version // empty' "$lock_file") ||
		die "$lock_file has no version for $agent_key"
	[[ $agent_version =~ ^[1-9][0-9]*$ ]] || die "$lock_file has an invalid version for $agent_key"
	environment_id=$(jq -er --arg key "$environment_key" '.resources[$key].id // empty' "$lock_file") ||
		die "$lock_file has no entry for $environment_key"

	local run_url="${GITHUB_SERVER_URL:-https://github.com}/$REPOSITORY/actions/runs/${GITHUB_RUN_ID:-0}"
	# Identifiers only. Nothing the pull request's author wrote goes into this message: the agent
	# reads the title, description and diff itself, as tool results.
	local kickoff="Review pull request #$PR_NUMBER in $REPOSITORY.
Base commit: $BASE_SHA
Head commit: $HEAD_SHA
The repository is mounted at /workspace/repo and checked out at the head commit.
Follow your instructions to read the pull request and submit one review with submit_review."

	session_id=$(jq -n \
		--arg agent "$agent_id" --argjson version "$agent_version" \
		--arg environment "$environment_id" --arg vault "$VAULT_ID" \
		--arg url "https://github.com/$REPOSITORY" --arg sha "$HEAD_SHA" --arg budget "$BUDGET_CENTS" \
		--arg title "PR #$PR_NUMBER review (${HEAD_SHA:0:12})" --arg kickoff "$kickoff" \
		--arg repository "$REPOSITORY" --arg pr "$PR_NUMBER" --arg run_url "$run_url" \
		'{
			agent: {type: "agent", id: $agent, version: $version},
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
	echo "Session $session_id (agent version $agent_version): $console"
	summary "### Claude review of #$PR_NUMBER"
	summary ""
	summary "- Head commit: \`${HEAD_SHA:0:12}\`"
	summary "- Session: [\`$session_id\`]($console)"

	local deadline=$((SECONDS + timeout_seconds)) failures=0 status type reason stop outcome=''
	local handled=0 waiting_on=0
	while [[ -z $outcome ]]; do
		if ((SECONDS >= deadline)); then
			interrupt_session
			outcome='timeout'
			break
		fi
		sleep "$poll_seconds"
		# The newest status event is the session's state; the status field on the session itself can
		# lag it. A new session has none until it first goes idle.
		if ! status=$(anthropic GET "/v1/sessions/$session_id/events?types%5B%5D=session.status_idle&types%5B%5D=session.status_running&types%5B%5D=session.status_terminated&order=desc&limit=1"); then
			failures=$((failures + 1))
			((failures < 5)) || die "Lost contact with the session after $failures failed polls: $console"
			continue
		fi
		type=$(jq -r '.data[0].type // "none"' <<<"$status")
		reason=$(jq -r '.data[0].stop_reason.type // ""' <<<"$status")
		stop=$(jq -c '[.data[0].stop_reason.event_ids // [] | .[]]' <<<"$status")
		# After the status, not before: the call that made the session idle is then certain to be in
		# the list. A call answered here makes the status just read stale, so look again first.
		if ! answer_tool_calls "$stop"; then
			failures=$((failures + 1))
			((failures < 5)) || die "Lost contact with the session after $failures failed polls: $console"
			continue
		fi
		failures=0
		((handled == 0)) || continue
		# Idle is not done: the session is also idle while it waits for submit_review's result, and
		# until the result it was just sent has restarted it. Only an idle with another stop reason, or
		# termination, ends the run.
		case $type:$reason in
		session.status_terminated:*) outcome=terminated ;;
		session.status_idle:requires_action)
			if ((waiting_on > 0)) || [[ $stop == '[]' ]]; then
				interrupt_session
				outcome=stuck
			fi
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

	local events report errors terminal
	events=$(list_events 'types%5B%5D=session.error&order=asc') ||
		die "Could not read the session's events: $console"
	report=$(jq -c '
		[.[] | select(.type == "session.error")] as $errors
		| {
			errors: ($errors | map(.error.type // "unknown") | unique),
			terminal: ($errors | map(select(.error.retry_status.type == "terminal") | .error.type // "unknown") | unique)
		}' <<<"$events") || die "Could not parse the session's events: $console"
	errors=$(jq -r '.errors | join(", ")' <<<"$report" | safe)
	terminal=$(jq -r '.terminal | join(", ")' <<<"$report" | safe)
	[[ -z $errors ]] || echo "::warning::The session reported errors: $errors"
	((extra_calls == 0)) || echo "::warning::The reviewer called submit_review again after the review was posted ($extra_calls times); the calls were refused"

	# From here on, report every problem before failing, so one run shows all of them.
	local failed='' links=''
	if ((posted)); then
		# The review is up; what happened to the session afterwards is only worth a warning.
		[[ $outcome == end_turn ]] || echo "::warning::The review was posted, but the session did not end cleanly ($outcome)"
		failed=$sticky_problem
	else
		case $outcome in
		budget_reached) failed="The session reached its budget of $(dollars "$BUDGET_CENTS") without submitting a review" ;;
		retries_exhausted) failed="The session gave up after repeated errors (${errors:-no error events}) without submitting a review" ;;
		refusal) failed="The model refused to continue" ;;
		timeout) failed="The session did not finish within $((timeout_seconds / 60)) minutes and was interrupted" ;;
		stuck) failed="The session is waiting for a tool confirmation and nobody can answer it. Check the permission policies in the agent definition" ;;
		terminated) failed="The session terminated${terminal:+ with an error ($terminal)} without submitting a review" ;;
		end_turn) failed="The session finished without submitting a review (see the session for why)" ;;
		*) failed="The session ended with an unexpected stop reason ($(safe <<<"$outcome"))" ;;
		esac
		# A refused submission is the more useful thing to read than how the session ended.
		if [[ -n $submit_problem ]]; then
			failed="The review was not posted: $submit_problem${outcome:+ (session: $outcome)}"
		fi
	fi
	if [[ -n $identity_problem ]]; then
		failed="${failed:+$failed; }$identity_problem"
	fi

	if [[ -n $failed ]]; then
		summary "- Result: failed ($failed)"
		die "$failed: $console"
	fi
	links=${sticky_url:+": $sticky_url"}
	links+=${review_url:+" (inline comments: $review_url)"}
	summary "- Result: review posted$links"
	echo "Review posted$links"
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
