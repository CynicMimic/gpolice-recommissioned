# Contributing to G-Police: Recommissioned

Playtest reports, documentation fixes and code changes are welcome. The [contributor build guide](https://github.com/CynicMimic/gpolice-recommissioned/blob/main/gp1/BUILDING.md) covers the first game. The [sequel guide](gp2/README.md) covers Weapons of Justice and GPed. Start with the [documentation index](gp1/docs/README.md) to find the component you want to change.

## Contributions and credit

By submitting original code or documentation for inclusion in the port, you offer it under the [port license](LICENSE.md). You retain copyright and give the maintainer permission to review, adapt, merge and distribute the contribution under those terms. Submit work you have the right to contribute. Identify any third-party material and its terms in the pull request.

The maintainer decides which changes enter the official branch and releases. When your contribution is accepted, we credit you in [CREDITS.md](CREDITS.md). Include your preferred public name or handle and a short description of your contribution in the pull request. If you already have a credit, you can update that entry.

You may also maintain a fork and publish your own free releases under the port license. Keep all earlier credits, add your contributors and include the credits file with your source and release packages. You can release a fork independently of any decision on your pull request.

## Help with a playtest

Open **Issues** and search for the symptom. If someone has already reported it, add a comment with your beta tag, Linux version, hardware and the steps that reproduced it. An independent confirmation on a different GPU or controller helps narrow down the cause. For a new problem, choose **New issue → Playtest bug report**. A documentation correction can also go straight into a pull request.

## Propose a change

1. Choose one problem. You can browse issues labelled `good first issue` or `help wanted` when available. For a larger feature, describe the idea in an issue first so you and the maintainer can agree on what the change should do.
2. Click **Fork** on the project page to create a copy under your account. To work locally, open **Code** on your fork, copy its clone URL and use `git clone` with that URL. Create a branch for the change, for example `git switch -c improve-disc-error`. For a small text edit you can use GitHub’s pencil button and follow the prompts in your browser. [GitHub’s first-contribution walkthrough](https://docs.github.com/en/get-started/exploring-projects-on-github/contributing-to-a-project)
3. For a port change, build the **branch you edited**. Follow the development build instructions in the source checkout. When testing installer changes, package your edited installer and follow the [Beta 2 installer guide](gp2/tools/beta2/INSTALL.md) with your own supported game media. Try the affected action and record the result. For a docs change, check the instructions or links you edited.
4. Review `git status` and stage the specific files you changed. Commit them with a short description and push your branch to your fork. Keep original game files, extracted assets, translated game code, snapshots, saves, build outputs and raw logs on your computer. Preserve applicable third-party notices.
5. On GitHub, click **Compare & pull request**. Set the base to the main project’s `main` and the head to your branch. Describe what changed, the issue it addresses, and how you tested it. Mention any part you could not test. If the change fixes issue 12, writing `Fixes #12` connects the two. Check **Files changed** before submitting.

The maintainer reviews the proposal and may request an adjustment. Push follow-up commits to the same branch to update the open pull request.
